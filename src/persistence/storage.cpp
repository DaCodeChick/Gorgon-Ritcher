#include <ct/persistence/storage.hpp>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

namespace CT::Persistence
{
namespace
{

constexpr std::size_t StagingAttemptLimit = 16u;

class FileDescriptor final
{
public:
  explicit FileDescriptor(int fd = -1) noexcept : fd_(fd) {}

  ~FileDescriptor() { Reset(); }

  FileDescriptor(const FileDescriptor&) = delete;
  FileDescriptor& operator=(const FileDescriptor&) = delete;

  [[nodiscard]] int Get() const noexcept { return fd_; }

  void Reset(int fd = -1) noexcept
  {
    if (fd_ >= 0)
      (void)::close(fd_);
    fd_ = fd;
  }

private:
  int fd_ = -1;
};

[[nodiscard]] Core::Status StorageError(Core::ErrorCategory category, const std::string& code,
                                        const std::string& message)
{
  return Core::Status::Error(category, code, message);
}

[[nodiscard]] std::string ErrnoText(int error)
{
  return std::string(std::strerror(error));
}

[[nodiscard]] bool IsAsciiLower(char character) noexcept
{
  return character >= 'a' && character <= 'z';
}

[[nodiscard]] bool IsAsciiDigit(char character) noexcept
{
  return character >= '0' && character <= '9';
}

[[nodiscard]] std::string HexEncode(std::string_view bytes)
{
  static constexpr char digits[] = "0123456789abcdef";
  std::string out;
  out.reserve(bytes.size() * 2u);
  for (const char character : bytes)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    out.push_back(digits[value >> 4u]);
    out.push_back(digits[value & 0x0Fu]);
  }
  return out;
}

struct FileInfo final
{
  bool exists{false};
  bool symlink{false};
  bool regular{false};
  bool directory{false};
  std::uint64_t size{0};
};

[[nodiscard]] FileInfo LstatPath(const std::filesystem::path& path, int& error)
{
  FileInfo info;
  struct stat status{};
  if (::lstat(path.c_str(), &status) != 0)
  {
    error = errno;
    if (error == ENOENT)
    {
      error = 0;
      return info;
    }
    return info;
  }
  error = 0;
  info.exists = true;
  info.symlink = S_ISLNK(status.st_mode);
  info.regular = S_ISREG(status.st_mode);
  info.directory = S_ISDIR(status.st_mode);
  if (info.regular && status.st_size > 0)
    info.size = static_cast<std::uint64_t>(status.st_size);
  return info;
}

[[nodiscard]] bool ValidateSlotTokenImpl(std::string_view slot) noexcept
{
  if (slot.empty() || slot.size() > MaxSlotTokenLength)
    return false;
  if (!IsAsciiLower(slot.front()) && !IsAsciiDigit(slot.front()))
    return false;
  for (const char character : slot)
    if (!IsAsciiLower(character) && !IsAsciiDigit(character) && character != '_' && character != '-')
      return false;
  return true;
}

[[nodiscard]] Core::Status EnsureTrustedRoot(const std::filesystem::path& root)
{
  if (root.empty())
    return StorageError(Core::ErrorCategory::Validation, "save.invalid_root", "Save root path is empty");
  std::error_code error;
  if (!std::filesystem::exists(root, error))
  {
    std::filesystem::create_directories(root, error);
    if (error)
      return StorageError(Core::ErrorCategory::Refused, "save.storage_failed",
                          "Cannot create save root: " + error.message());
  }
  int lstatError = 0;
  const FileInfo info = LstatPath(root, lstatError);
  if (lstatError != 0)
    return StorageError(Core::ErrorCategory::Refused, "save.storage_failed",
                        "Cannot inspect save root: " + ErrnoText(lstatError));
  if (info.symlink)
    return StorageError(Core::ErrorCategory::Validation, "save.symlink_refused",
                        "Save root must not be a symbolic link");
  if (!info.directory)
    return StorageError(Core::ErrorCategory::Validation, "save.invalid_root", "Save root is not a directory");
  return Core::Status::Ok();
}

[[nodiscard]] Core::Status EnsureDirectoryNoSymlink(const std::filesystem::path& path, bool create)
{
  int lstatError = 0;
  FileInfo info = LstatPath(path, lstatError);
  if (lstatError != 0)
    return StorageError(Core::ErrorCategory::Refused, "save.storage_failed",
                        "Cannot inspect slot directory path: " + ErrnoText(lstatError));
  if (info.exists)
  {
    if (info.symlink)
      return StorageError(Core::ErrorCategory::Validation, "save.symlink_refused",
                          "Slot path component must not be a symbolic link: " + path.filename().string());
    if (!info.directory)
      return StorageError(Core::ErrorCategory::Validation, "save.invalid_slot",
                          "Slot path component is not a directory: " + path.filename().string());
    return Core::Status::Ok();
  }
  if (!create)
    return StorageError(Core::ErrorCategory::Refused, "save.missing_slot", "Save slot directory does not exist");
  if (::mkdir(path.c_str(), 0700) != 0)
  {
    const int mkdirError = errno;
    if (mkdirError != EEXIST)
      return StorageError(Core::ErrorCategory::Refused, "save.storage_failed",
                          "Cannot create slot directory: " + ErrnoText(mkdirError));
    lstatError = 0;
    info = LstatPath(path, lstatError);
    if (lstatError != 0 || !info.exists || info.symlink || !info.directory)
      return StorageError(Core::ErrorCategory::Validation, "save.invalid_slot", "Slot directory path is invalid");
  }
  return Core::Status::Ok();
}

[[nodiscard]] Core::Status EnsureSlotHierarchy(const std::filesystem::path& root, const Content::ContentID& campaignID,
                                               std::string_view slot, bool create, std::filesystem::path& out)
{
  if (Core::Status status = EnsureTrustedRoot(root); !status.IsOk())
    return status;
  std::filesystem::path directory;
  if (Core::Status status = BuildSlotDirectory(root, campaignID, slot, directory); !status.IsOk())
    return status;
  if (!create)
  {
    int lstatError = 0;
    const FileInfo info = LstatPath(directory, lstatError);
    if (lstatError != 0)
      return StorageError(Core::ErrorCategory::Refused, "save.storage_failed",
                          "Cannot inspect slot directory: " + ErrnoText(lstatError));
    if (!info.exists)
      return StorageError(Core::ErrorCategory::Refused, "save.missing_slot", "Save slot directory does not exist");
    if (info.symlink)
      return StorageError(Core::ErrorCategory::Validation, "save.symlink_refused",
                          "Save slot directory must not be a symbolic link");
    if (!info.directory)
      return StorageError(Core::ErrorCategory::Validation, "save.invalid_slot", "Save slot path is not a directory");
    out = std::move(directory);
    return Core::Status::Ok();
  }
  std::filesystem::path current = root;
  const std::filesystem::path relative = directory.lexically_relative(root);
  for (const std::filesystem::path& component : relative)
  {
    if (component.empty() || component == ".")
      continue;
    current /= component;
    if (Core::Status status = EnsureDirectoryNoSymlink(current, true); !status.IsOk())
      return status;
  }
  out = std::move(directory);
  return Core::Status::Ok();
}

class SlotLock final
{
public:
  SlotLock() = default;
  SlotLock(const SlotLock&) = delete;
  SlotLock& operator=(const SlotLock&) = delete;
  ~SlotLock()
  {
    if (fd_ >= 0)
    {
      (void)::flock(fd_, LOCK_UN);
      (void)::close(fd_);
    }
  }

  [[nodiscard]] Core::Status Acquire(const std::filesystem::path& directory)
  {
    const std::filesystem::path lockPath = directory / ".lock";
    const int fd = ::open(lockPath.c_str(), O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0)
    {
      const int openError = errno;
      if (openError == ELOOP)
        return StorageError(Core::ErrorCategory::Validation, "save.symlink_refused",
                            "Slot lock file must not be a symbolic link");
      return StorageError(Core::ErrorCategory::Refused, "save.storage_failed",
                          "Cannot open slot lock file: " + ErrnoText(openError));
    }
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0)
    {
      const int lockError = errno;
      (void)::close(fd);
      if (lockError == EWOULDBLOCK || lockError == EAGAIN)
        return StorageError(Core::ErrorCategory::Refused, "save.slot_locked",
                            "Save slot is locked by another writer or reader");
      return StorageError(Core::ErrorCategory::Refused, "save.storage_failed",
                          "Cannot lock slot: " + ErrnoText(lockError));
    }
    fd_ = fd;
    return Core::Status::Ok();
  }

private:
  int fd_{-1};
};

[[nodiscard]] Core::Status ReadBoundedFile(const std::filesystem::path& path, std::size_t maxBytes, std::string& out,
                                           std::string& failureCode)
{
  const FileDescriptor fd(::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC));
  if (fd.Get() < 0)
  {
    const int openError = errno;
    failureCode = openError == ELOOP ? "save.symlink_refused" : "save.read_failed";
    return StorageError(Core::ErrorCategory::Refused, failureCode,
                        "Cannot open save artifact: " + ErrnoText(openError));
  }
  struct stat status{};
  if (::fstat(fd.Get(), &status) != 0)
  {
    const int statError = errno;
    failureCode = "save.read_failed";
    return StorageError(Core::ErrorCategory::Refused, failureCode,
                        "Cannot inspect save artifact: " + ErrnoText(statError));
  }
  if (!S_ISREG(status.st_mode))
  {
    failureCode = "save.invalid_artifact";
    return StorageError(Core::ErrorCategory::Validation, failureCode, "Save artifact is not a regular file");
  }
  if (status.st_size < 0 || static_cast<std::uint64_t>(status.st_size) > maxBytes)
  {
    failureCode = "save.limit_exceeded";
    return StorageError(Core::ErrorCategory::ResourceExhausted, failureCode,
                        "Save artifact exceeds configured maximum byte length");
  }
  std::string result;
  result.reserve(static_cast<std::size_t>(status.st_size));
  char buffer[8192];
  while (true)
  {
    const ssize_t readCount = ::read(fd.Get(), buffer, sizeof(buffer));
    if (readCount < 0)
    {
      if (errno == EINTR)
        continue;
      const int readError = errno;
      failureCode = "save.read_failed";
      return StorageError(Core::ErrorCategory::Refused, failureCode,
                          "Cannot read save artifact: " + ErrnoText(readError));
    }
    if (readCount == 0)
      break;
    if (result.size() + static_cast<std::size_t>(readCount) > maxBytes)
    {
      failureCode = "save.limit_exceeded";
      return StorageError(Core::ErrorCategory::ResourceExhausted, failureCode,
                          "Save artifact exceeds configured maximum byte length");
    }
    result.append(buffer, static_cast<std::size_t>(readCount));
  }
  out = std::move(result);
  return Core::Status::Ok();
}

[[nodiscard]] Core::Status WriteBytes(int fd, std::string_view bytes, const std::size_t* partialLimit, bool& partial,
                                      int& errorOut)
{
  std::size_t offset = 0;
  const std::size_t target = partialLimit == nullptr ? bytes.size() : std::min(*partialLimit, bytes.size());
  while (offset < target)
  {
    const ssize_t written = ::write(fd, bytes.data() + offset, target - offset);
    if (written < 0)
    {
      if (errno == EINTR)
        continue;
      errorOut = errno;
      return Core::Status::Error(Core::ErrorCategory::Refused, "save.write_failed",
                                 "Cannot write save artifact: " + ErrnoText(errorOut));
    }
    if (written == 0)
    {
      errorOut = EIO;
      return Core::Status::Error(Core::ErrorCategory::Refused, "save.write_failed",
                                 "Save artifact write made no progress");
    }
    offset += static_cast<std::size_t>(written);
  }
  partial = partialLimit != nullptr && target < bytes.size();
  return Core::Status::Ok();
}

void BestEffortUnlink(const std::filesystem::path& path) noexcept
{
  (void)::unlink(path.c_str());
}

[[nodiscard]] Core::Status FsyncDirectory(const std::filesystem::path& directory, bool injectFailure,
                                          bool injectUnsupported, bool& unsupported)
{
  unsupported = false;
  if (injectFailure)
    return StorageError(Core::ErrorCategory::Refused, "save.directory_sync_failed",
                        "Injected directory synchronization failure");
  if (injectUnsupported)
  {
    unsupported = true;
    return Core::Status::Ok();
  }
  const FileDescriptor fd(::open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
  if (fd.Get() < 0)
    return StorageError(Core::ErrorCategory::Refused, "save.directory_sync_failed",
                        "Cannot open slot directory for synchronization: " + ErrnoText(errno));
  const int syncResult = ::fsync(fd.Get());
  const int syncError = errno;
  if (syncResult != 0)
  {
    if (syncError == EINVAL || syncError == ENOTSUP)
    {
      unsupported = true;
      return Core::Status::Ok();
    }
    return StorageError(Core::ErrorCategory::Refused, "save.directory_sync_failed",
                        "Cannot synchronize slot directory: " + ErrnoText(syncError));
  }
  return Core::Status::Ok();
}

[[nodiscard]] PublicationResult NotCommittedResult(Core::Status status, bool previousRecoverable,
                                                   bool recoveryRecommended = false)
{
  PublicationResult result;
  result.status = std::move(status);
  result.previousRecoverable = previousRecoverable;
  result.recoveryRecommended = recoveryRecommended;
  return result;
}

[[nodiscard]] Core::Status CreateStagingFile(const std::filesystem::path& directory, bool injectCreateFailure,
                                             int& fdOut, std::filesystem::path& pathOut)
{
  if (injectCreateFailure)
    return StorageError(Core::ErrorCategory::Refused, "save.create_failed", "Injected staging file creation failure");
  static std::atomic<std::uint64_t> sequence{0};
  for (std::size_t attempt = 0; attempt < StagingAttemptLimit; ++attempt)
  {
    const std::uint64_t id = sequence.fetch_add(1u, std::memory_order_relaxed) + 1u;
    const std::string name = std::string(StagingFilePrefix) + std::to_string(static_cast<long long>(::getpid())) + "-" +
                             std::to_string(id) + ".tmp";
    const std::filesystem::path path = directory / name;
    const int fd = ::open(path.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd >= 0)
    {
      fdOut = fd;
      pathOut = path;
      return Core::Status::Ok();
    }
    const int openError = errno;
    if (openError == EEXIST)
      continue;
    if (openError == ELOOP)
      return StorageError(Core::ErrorCategory::Validation, "save.symlink_refused",
                          "Staging path collided with a symbolic link");
    return StorageError(Core::ErrorCategory::Refused, "save.create_failed",
                        "Cannot create staging file: " + ErrnoText(openError));
  }
  return StorageError(Core::ErrorCategory::ResourceExhausted, "save.limit_exceeded",
                      "Cannot allocate a unique staging file name");
}

[[nodiscard]] std::vector<std::filesystem::path> ListStagingFiles(const std::filesystem::path& directory,
                                                                  std::size_t limit, bool& exceeded)
{
  std::vector<std::filesystem::path> stages;
  exceeded = false;
  std::error_code error;
  for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(directory, error))
  {
    if (error)
      break;
    const std::string name = entry.path().filename().string();
    if (name.rfind(std::string(StagingFilePrefix), 0u) != 0u)
      continue;
    if (stages.size() >= limit)
    {
      exceeded = true;
      return {};
    }
    stages.push_back(entry.path());
  }
  std::sort(stages.begin(), stages.end());
  return stages;
}

[[nodiscard]] Core::Status CleanupStaging(const std::filesystem::path& directory, const StorageOptions& options,
                                          std::size_t& removedCount, std::string& failureCode)
{
  if (options.faults.fault == StorageFault::Cleanup)
  {
    failureCode = "save.cleanup_failed";
    return StorageError(Core::ErrorCategory::Refused, failureCode, "Injected staging cleanup failure");
  }
  bool exceeded = false;
  const std::vector<std::filesystem::path> stages =
    ListStagingFiles(directory, options.limits.maxRecoveryArtifacts, exceeded);
  if (exceeded)
  {
    failureCode = "save.limit_exceeded";
    return StorageError(Core::ErrorCategory::ResourceExhausted, failureCode,
                        "Staging artifact count exceeds configured recovery limit");
  }
  for (const std::filesystem::path& stage : stages)
  {
    if (::unlink(stage.c_str()) != 0)
    {
      failureCode = "save.cleanup_failed";
      return StorageError(Core::ErrorCategory::Refused, failureCode,
                          "Cannot remove abandoned staging artifact: " + ErrnoText(errno));
    }
    ++removedCount;
  }
  return Core::Status::Ok();
}

[[nodiscard]] Core::Status ParseSlotSave(const std::filesystem::path& path, const Content::ContentID& campaignID,
                                         const SaveLimits& limits, SaveDocument& out, std::string& rawOut,
                                         std::string& failureCode)
{
  if (Core::Status status = ReadBoundedFile(path, limits.maxFileBytes, rawOut, failureCode); !status.IsOk())
    return status;
  SaveDocument parsed;
  if (Core::Status status = ParseSaveDocument(rawOut, parsed, limits); !status.IsOk())
  {
    failureCode = status.Diagnostics().front().code;
    return status;
  }
  if (parsed.envelope.campaignID != campaignID)
  {
    failureCode = "save.campaign_mismatch";
    return StorageError(Core::ErrorCategory::Validation, failureCode,
                        "Save artifact campaign identity does not match requested campaign");
  }
  if (parsed.envelope.generation == 0u)
  {
    failureCode = "save.invalid_generation";
    return StorageError(Core::ErrorCategory::Validation, failureCode, "Published save artifact has generation zero");
  }
  out = std::move(parsed);
  return Core::Status::Ok();
}

[[nodiscard]] std::size_t RecoveryDiagnosticBytes(const RecoveryReport& report) noexcept
{
  std::size_t total = 0;
  for (const Core::Diagnostic& diagnostic : report.diagnostics)
    total += diagnostic.code.size() + diagnostic.message.size();
  return total;
}

void AddRecoveryDiagnostic(RecoveryReport& report, const SaveLimits& limits, Core::ErrorCategory category,
                           const std::string& code, const std::string& message)
{
  const std::size_t used = RecoveryDiagnosticBytes(report);
  if (used >= limits.maxDiagnosticBytes)
    return;
  std::size_t remaining = limits.maxDiagnosticBytes - used;
  Core::Diagnostic diagnostic;
  diagnostic.category = category;
  diagnostic.code = code.size() <= remaining ? code : code.substr(0, remaining);
  remaining -= diagnostic.code.size();
  diagnostic.message = message.size() <= remaining ? message : message.substr(0, remaining);
  report.diagnostics.push_back(std::move(diagnostic));
}

void AddInspectionDiagnostic(SlotInspection& inspection, const SaveLimits& limits, Core::ErrorCategory category,
                             const std::string& code, const std::string& message)
{
  std::size_t used = 0;
  for (const Core::Diagnostic& diagnostic : inspection.diagnostics)
    used += diagnostic.code.size() + diagnostic.message.size();
  if (used >= limits.maxDiagnosticBytes)
    return;
  std::size_t remaining = limits.maxDiagnosticBytes - used;
  Core::Diagnostic diagnostic;
  diagnostic.category = category;
  diagnostic.code = code.size() <= remaining ? code : code.substr(0, remaining);
  remaining -= diagnostic.code.size();
  diagnostic.message = message.size() <= remaining ? message : message.substr(0, remaining);
  inspection.diagnostics.push_back(std::move(diagnostic));
}

void CopyStatusDiagnostic(RecoveryReport& report, const SaveLimits& limits, const Core::Status& status)
{
  if (status.Diagnostics().empty())
    return;
  const Core::Diagnostic& diagnostic = status.Diagnostics().front();
  AddRecoveryDiagnostic(report, limits, diagnostic.category, diagnostic.code, diagnostic.message);
}

struct LoadedArtifact final
{
  bool exists{false};
  bool symlink{false};
  bool valid{false};
  SaveDocument document{};
  std::string raw{};
  std::string code{};
  Core::Status status{};
};

[[nodiscard]] LoadedArtifact LoadArtifact(const std::filesystem::path& path, const Content::ContentID& campaignID,
                                          const SaveLimits& limits)
{
  LoadedArtifact artifact;
  int lstatError = 0;
  const FileInfo info = LstatPath(path, lstatError);
  if (lstatError != 0)
  {
    artifact.exists = true;
    artifact.code = "save.read_failed";
    artifact.status = StorageError(Core::ErrorCategory::Refused, artifact.code, "Cannot inspect save artifact");
    return artifact;
  }
  if (!info.exists)
    return artifact;
  artifact.exists = true;
  if (info.symlink)
  {
    artifact.symlink = true;
    artifact.code = "save.symlink_refused";
    artifact.status =
      StorageError(Core::ErrorCategory::Validation, artifact.code, "Save artifact must not be a symbolic link");
    return artifact;
  }
  if (!info.regular)
  {
    artifact.code = "save.invalid_artifact";
    artifact.status =
      StorageError(Core::ErrorCategory::Validation, artifact.code, "Save artifact is not a regular file");
    return artifact;
  }
  std::string code;
  artifact.status = ParseSlotSave(path, campaignID, limits, artifact.document, artifact.raw, code);
  artifact.code = code;
  artifact.valid = artifact.status.IsOk();
  return artifact;
}

[[nodiscard]] Core::Status WriteRecoveryStaging(const std::filesystem::path& directory, std::string_view bytes,
                                                const StorageOptions& options, std::filesystem::path& stagePath)
{
  int fd = -1;
  std::filesystem::path path;
  if (Core::Status status = CreateStagingFile(directory, options.faults.fault == StorageFault::CreateStaging, fd, path);
      !status.IsOk())
    return status;
  bool failed = false;
  Core::Status result;
  switch (options.faults.fault)
  {
    case StorageFault::Write:
      result = StorageError(Core::ErrorCategory::Refused, "save.write_failed", "Injected staging write failure");
      failed = true;
      break;
    case StorageFault::PartialWrite:
    {
      int error = 0;
      bool partial = false;
      result = WriteBytes(fd, bytes, &options.faults.partialBytes, partial, error);
      if (result.IsOk())
        result = StorageError(Core::ErrorCategory::Refused, "save.write_failed", "Injected partial staging write");
      failed = true;
      break;
    }
    default:
    {
      int error = 0;
      bool partial = false;
      result = WriteBytes(fd, bytes, nullptr, partial, error);
      if (!result.IsOk())
        failed = true;
      break;
    }
  }
  if (!failed)
  {
    if (options.faults.fault == StorageFault::SyncFile)
    {
      result = StorageError(Core::ErrorCategory::Refused, "save.sync_failed", "Injected staged file sync failure");
      failed = true;
    }
    else if (::fsync(fd) != 0)
    {
      result = StorageError(Core::ErrorCategory::Refused, "save.sync_failed",
                            "Cannot synchronize staged file: " + ErrnoText(errno));
      failed = true;
    }
  }
  if (::close(fd) != 0 && !failed)
  {
    result =
      StorageError(Core::ErrorCategory::Refused, "save.write_failed", "Cannot close staged file: " + ErrnoText(errno));
    failed = true;
  }
  if (failed)
  {
    BestEffortUnlink(path);
    return result;
  }
  stagePath = std::move(path);
  return Core::Status::Ok();
}

} // namespace

const char* ToString(PublicationDisposition disposition) noexcept
{
  switch (disposition)
  {
    case PublicationDisposition::NotCommitted:
      return "not_committed";
    case PublicationDisposition::CommittedSynchronizationFailed:
      return "committed_synchronization_failed";
    case PublicationDisposition::CommittedSynchronizationUnsupported:
      return "committed_synchronization_unsupported";
    case PublicationDisposition::CommittedSynchronized:
      return "committed_synchronized";
  }
  return "not_committed";
}

const char* ToString(PublicationSyncOutcome outcome) noexcept
{
  switch (outcome)
  {
    case PublicationSyncOutcome::NotAttempted:
      return "not_attempted";
    case PublicationSyncOutcome::Complete:
      return "complete";
    case PublicationSyncOutcome::Unsupported:
      return "unsupported";
    case PublicationSyncOutcome::Failed:
      return "failed";
  }
  return "not_attempted";
}

Core::Status ValidateSlotToken(std::string_view slot)
{
  if (!ValidateSlotTokenImpl(slot))
    return StorageError(Core::ErrorCategory::Validation, "save.invalid_slot",
                        "Save slot must be 1..48 lowercase ASCII letters/digits/underscore/hyphen and start "
                        "with a lowercase letter or digit");
  return Core::Status::Ok();
}

Core::Status BuildSlotDirectory(const std::filesystem::path& root, const Content::ContentID& campaignID,
                                std::string_view slot, std::filesystem::path& out)
{
  if (!campaignID.Valid())
    return StorageError(Core::ErrorCategory::Validation, "save.invalid_campaign",
                        "Save slot requires a valid campaign identity");
  if (Core::Status status = ValidateSlotToken(slot); !status.IsOk())
    return status;
  std::filesystem::path directory = root;
  directory /= "campaigns";
  directory /= HexEncode(campaignID.NamespaceName().Value());
  directory /= HexEncode(campaignID.Family().Value());
  directory /= HexEncode(campaignID.LocalName().Value());
  directory /= "slot-" + std::string(slot);
  out = std::move(directory);
  return Core::Status::Ok();
}

PublicationResult SaveToSlot(const std::filesystem::path& root, const Content::ContentID& campaignID,
                             std::string_view slot, SaveDocument document, const StorageOptions& options)
{
  const auto fail = [](Core::Status status, bool previousRecoverable = false, bool recoveryRecommended = false)
  { return NotCommittedResult(std::move(status), previousRecoverable, recoveryRecommended); };
  if (document.envelope.campaignID != campaignID || document.campaign.campaignID != campaignID)
    return fail(StorageError(Core::ErrorCategory::Validation, "save.campaign_mismatch",
                             "Save document campaign identity does not match requested slot campaign"));
  if (Core::Status status = ValidateSaveDocument(document, options.limits); !status.IsOk())
    return fail(std::move(status));
  std::filesystem::path directory;
  if (Core::Status status = EnsureSlotHierarchy(root, campaignID, slot, true, directory); !status.IsOk())
    return fail(std::move(status));
  SlotLock lock;
  if (Core::Status status = lock.Acquire(directory); !status.IsOk())
    return fail(std::move(status));

  std::string failureCode;
  std::size_t removedStaging = 0;
  if (Core::Status status = CleanupStaging(directory, options, removedStaging, failureCode); !status.IsOk())
    return fail(std::move(status));
  (void)removedStaging;

  const std::filesystem::path currentPath = directory / std::string(CurrentSaveFileName);
  const std::filesystem::path previousPath = directory / std::string(PreviousSaveFileName);
  int lstatError = 0;
  const FileInfo currentInfo = LstatPath(currentPath, lstatError);
  if (lstatError != 0)
    return fail(StorageError(Core::ErrorCategory::Refused, "save.storage_failed",
                             "Cannot inspect active save artifact: " + ErrnoText(lstatError)));
  if (currentInfo.exists && currentInfo.symlink)
    return fail(StorageError(Core::ErrorCategory::Validation, "save.symlink_refused",
                             "Active save file must not be a symbolic link"));
  if (currentInfo.exists && !currentInfo.regular)
    return fail(
      StorageError(Core::ErrorCategory::Validation, "save.invalid_artifact", "Active save path is not a regular file"));
  lstatError = 0;
  const FileInfo previousInfo = LstatPath(previousPath, lstatError);
  if (lstatError != 0)
    return fail(StorageError(Core::ErrorCategory::Refused, "save.storage_failed",
                             "Cannot inspect previous save artifact: " + ErrnoText(lstatError)));
  if (previousInfo.exists && previousInfo.symlink)
    return fail(StorageError(Core::ErrorCategory::Validation, "save.symlink_refused",
                             "Previous save file must not be a symbolic link"));
  if (previousInfo.exists && !previousInfo.regular)
    return fail(StorageError(Core::ErrorCategory::Validation, "save.invalid_artifact",
                             "Previous save path is not a regular file"));

  std::uint64_t maximumGeneration = 0;
  std::optional<SaveDocument> currentDocument;
  std::optional<SaveDocument> previousDocument;
  if (currentInfo.exists)
  {
    SaveDocument parsed;
    std::string raw;
    if (Core::Status status = ParseSlotSave(currentPath, campaignID, options.limits, parsed, raw, failureCode);
        !status.IsOk())
      return fail(
        StorageError(Core::ErrorCategory::Refused, "save.recovery_required",
                     "Existing active save cannot be safely replaced; recover the slot first (" + failureCode + ")"),
        false, true);
    currentDocument = parsed;
    maximumGeneration = std::max(maximumGeneration, parsed.envelope.generation);
  }
  const bool previousRecoverable = currentDocument.has_value();
  if (previousInfo.exists)
  {
    SaveDocument parsed;
    std::string raw;
    if (Core::Status status = ParseSlotSave(previousPath, campaignID, options.limits, parsed, raw, failureCode);
        !status.IsOk())
      return fail(
        StorageError(Core::ErrorCategory::Refused, "save.recovery_required",
                     "Existing previous save is invalid; recover the slot before saving (" + failureCode + ")"),
        previousRecoverable, true);
    previousDocument = parsed;
    maximumGeneration = std::max(maximumGeneration, parsed.envelope.generation);
  }
  if (previousDocument.has_value() && !currentDocument.has_value())
    return fail(StorageError(Core::ErrorCategory::Refused, "save.recovery_required",
                             "Slot has only a previous-generation save; run recovery before saving"),
                true, true);
  if (currentDocument.has_value() && previousDocument.has_value())
  {
    if (previousDocument->envelope.generation > currentDocument->envelope.generation ||
        (previousDocument->envelope.generation == currentDocument->envelope.generation &&
         !(*previousDocument == *currentDocument)))
      return fail(StorageError(Core::ErrorCategory::Refused, "save.recovery_required",
                               "Slot generations are ambiguous; run recovery before saving"),
                  true, true);
  }
  if (maximumGeneration == UINT64_MAX)
    return fail(StorageError(Core::ErrorCategory::ResourceExhausted, "save.generation_exhausted",
                             "Save slot generation counter is exhausted"),
                previousRecoverable);
  const std::uint64_t nextGeneration = maximumGeneration + 1u;
  document.envelope.generation = nextGeneration;
  if (Core::Status status = ValidateSaveDocument(document, options.limits); !status.IsOk())
    return fail(std::move(status), previousRecoverable);

  std::string bytes;
  if (Core::Status status = SerializeSaveDocument(document, bytes, options.limits); !status.IsOk())
    return fail(std::move(status), previousRecoverable);

  int stageFd = -1;
  std::filesystem::path stagePath;
  if (Core::Status status =
        CreateStagingFile(directory, options.faults.fault == StorageFault::CreateStaging, stageFd, stagePath);
      !status.IsOk())
    return fail(std::move(status), previousRecoverable);

  bool writeFailed = false;
  Core::Status writeStatus;
  switch (options.faults.fault)
  {
    case StorageFault::Write:
      writeStatus = StorageError(Core::ErrorCategory::Refused, "save.write_failed", "Injected staging write failure");
      writeFailed = true;
      break;
    case StorageFault::PartialWrite:
    {
      int error = 0;
      bool partial = false;
      writeStatus = WriteBytes(stageFd, bytes, &options.faults.partialBytes, partial, error);
      if (writeStatus.IsOk())
        writeStatus =
          StorageError(Core::ErrorCategory::Refused, "save.write_failed", "Injected partial staging write failure");
      writeFailed = true;
      break;
    }
    default:
    {
      int error = 0;
      bool partial = false;
      writeStatus = WriteBytes(stageFd, bytes, nullptr, partial, error);
      if (!writeStatus.IsOk())
        writeFailed = true;
      break;
    }
  }
  if (!writeFailed)
  {
    if (options.faults.fault == StorageFault::SyncFile)
    {
      writeStatus = StorageError(Core::ErrorCategory::Refused, "save.sync_failed", "Injected staged file sync failure");
      writeFailed = true;
    }
    else if (::fsync(stageFd) != 0)
    {
      writeStatus = StorageError(Core::ErrorCategory::Refused, "save.sync_failed",
                                 "Cannot synchronize staged save: " + ErrnoText(errno));
      writeFailed = true;
    }
  }
  if (::close(stageFd) != 0 && !writeFailed)
  {
    writeStatus =
      StorageError(Core::ErrorCategory::Refused, "save.write_failed", "Cannot close staged save: " + ErrnoText(errno));
    writeFailed = true;
  }
  if (writeFailed)
  {
    BestEffortUnlink(stagePath);
    return fail(std::move(writeStatus), previousRecoverable);
  }

  if (options.faults.fault == StorageFault::InvalidStagedData)
  {
    const FileDescriptor corruptFd(::open(stagePath.c_str(), O_WRONLY | O_NOFOLLOW | O_CLOEXEC));
    if (corruptFd.Get() >= 0)
    {
      const char marker = '~';
      (void)::pwrite(corruptFd.Get(), &marker, 1u, 0);
      (void)::fsync(corruptFd.Get());
    }
  }
  std::string stagedRaw;
  SaveDocument stagedDocument;
  std::string stagedFailure;
  Core::Status stagedStatus =
    ParseSlotSave(stagePath, campaignID, options.limits, stagedDocument, stagedRaw, stagedFailure);
  if (!stagedStatus.IsOk() || !(stagedDocument == document) || options.faults.fault == StorageFault::InvalidStagedData)
  {
    BestEffortUnlink(stagePath);
    return fail(StorageError(Core::ErrorCategory::Validation, "save.invalid_staged_data",
                             "Staged save failed read-back validation before publication"),
                previousRecoverable);
  }

  bool movedCurrentToBackup = false;
  if (currentInfo.exists)
  {
    if (options.faults.fault == StorageFault::BackupRename)
    {
      BestEffortUnlink(stagePath);
      return fail(
        StorageError(Core::ErrorCategory::Refused, "save.backup_rename_failed", "Injected backup rename failure"),
        previousRecoverable);
    }
    if (::rename(currentPath.c_str(), previousPath.c_str()) != 0)
    {
      const int renameError = errno;
      BestEffortUnlink(stagePath);
      return fail(StorageError(Core::ErrorCategory::Refused, "save.backup_rename_failed",
                               "Cannot preserve previous save: " + ErrnoText(renameError)),
                  previousRecoverable);
    }
    movedCurrentToBackup = true;
  }

  const bool failPublish =
    options.faults.fault == StorageFault::PublishRename || options.faults.fault == StorageFault::RollbackRename;
  if (failPublish || ::rename(stagePath.c_str(), currentPath.c_str()) != 0)
  {
    const int publishError = failPublish ? 0 : errno;
    std::string rollbackFailure;
    if (movedCurrentToBackup)
    {
      if (options.faults.fault == StorageFault::RollbackRename)
        rollbackFailure = " Injected rollback rename failure; previous save remains recoverable as backup.";
      else if (::rename(previousPath.c_str(), currentPath.c_str()) != 0)
        rollbackFailure = " Previous save remains recoverable as backup (" + ErrnoText(errno) + ").";
    }
    BestEffortUnlink(stagePath);
    return fail(StorageError(Core::ErrorCategory::Refused, "save.publish_failed",
                             failPublish ? "Injected publish rename failure" + rollbackFailure
                                         : "Cannot publish staged save: " + ErrnoText(publishError) + rollbackFailure),
                previousRecoverable, !rollbackFailure.empty());
  }

  bool syncUnsupported = false;
  Core::Status syncStatus =
    FsyncDirectory(directory, options.faults.fault == StorageFault::DirectorySync,
                   options.faults.fault == StorageFault::DirectorySyncUnsupported, syncUnsupported);
  PublicationResult result;
  result.status = syncStatus;
  result.boundaryCrossed = true;
  result.generation = nextGeneration;
  result.previousRecoverable = previousRecoverable;
  result.retryMayPublishAnotherGeneration = true;
  if (!syncStatus.IsOk())
  {
    result.disposition = PublicationDisposition::CommittedSynchronizationFailed;
    result.synchronization = PublicationSyncOutcome::Failed;
    result.recoveryRecommended = true;
    return result;
  }
  if (syncUnsupported)
  {
    result.disposition = PublicationDisposition::CommittedSynchronizationUnsupported;
    result.synchronization = PublicationSyncOutcome::Unsupported;
    return result;
  }
  result.disposition = PublicationDisposition::CommittedSynchronized;
  result.synchronization = PublicationSyncOutcome::Complete;
  return result;
}

Core::Status LoadFromSlot(const std::filesystem::path& root, const Content::ContentID& campaignID,
                          std::string_view slot, SaveDocument& out, const StorageOptions& options)
{
  std::filesystem::path directory;
  if (Core::Status status = EnsureSlotHierarchy(root, campaignID, slot, false, directory); !status.IsOk())
    return status;
  SlotLock lock;
  if (Core::Status status = lock.Acquire(directory); !status.IsOk())
    return status;
  const std::filesystem::path currentPath = directory / std::string(CurrentSaveFileName);
  int lstatError = 0;
  const FileInfo info = LstatPath(currentPath, lstatError);
  if (lstatError != 0)
    return StorageError(Core::ErrorCategory::Refused, "save.storage_failed",
                        "Cannot inspect active save: " + ErrnoText(lstatError));
  if (!info.exists)
    return StorageError(Core::ErrorCategory::Refused, "save.missing_save", "Save slot has no active save");
  if (info.symlink)
    return StorageError(Core::ErrorCategory::Validation, "save.symlink_refused",
                        "Active save file must not be a symbolic link");
  SaveDocument parsed;
  std::string raw;
  std::string failureCode;
  if (Core::Status status = ParseSlotSave(currentPath, campaignID, options.limits, parsed, raw, failureCode);
      !status.IsOk())
    return status;
  out = std::move(parsed);
  return Core::Status::Ok();
}

Core::Status InspectSlot(const std::filesystem::path& root, const Content::ContentID& campaignID, std::string_view slot,
                         SlotInspection& out, const StorageOptions& options)
{
  std::filesystem::path directory;
  if (Core::Status status = EnsureSlotHierarchy(root, campaignID, slot, false, directory); !status.IsOk())
    return status;
  SlotLock lock;
  if (Core::Status status = lock.Acquire(directory); !status.IsOk())
    return status;
  SlotInspection inspection;
  bool exceeded = false;
  const std::vector<std::filesystem::path> stages =
    ListStagingFiles(directory, options.limits.maxRecoveryArtifacts, exceeded);
  if (exceeded)
    return StorageError(Core::ErrorCategory::ResourceExhausted, "save.limit_exceeded",
                        "Staging artifact count exceeds configured recovery limit");
  for (const std::filesystem::path& stage : stages)
    inspection.artifacts.push_back(
      SlotArtifactInfo{stage.filename().string(), "staging", false, false, 0, "uncommitted"});
  const auto addArtifact = [&](const char* kind, const std::filesystem::path& path, bool& existsOut, bool& validOut,
                               std::optional<SaveDocument>& documentOut)
  {
    int lstatError = 0;
    const FileInfo info = LstatPath(path, lstatError);
    if (lstatError != 0)
    {
      SlotArtifactInfo artifact;
      artifact.name = path.filename().string();
      artifact.kind = kind;
      artifact.code = "save.read_failed";
      inspection.artifacts.push_back(std::move(artifact));
      if (std::string_view(kind) == "current")
        AddInspectionDiagnostic(inspection, options.limits, Core::ErrorCategory::Refused, "save.read_failed",
                                "Cannot inspect active save artifact");
      return;
    }
    if (!info.exists)
      return;
    existsOut = true;
    SlotArtifactInfo artifact;
    artifact.name = path.filename().string();
    artifact.kind = kind;
    artifact.symlink = info.symlink;
    if (info.symlink)
    {
      artifact.code = "save.symlink_refused";
      inspection.diagnostics.push_back(Core::Diagnostic{Core::ErrorCategory::Validation, artifact.code,
                                                        "Save artifact is a symbolic link and was not followed"});
    }
    else
    {
      LoadedArtifact loaded = LoadArtifact(path, campaignID, options.limits);
      artifact.valid = loaded.valid;
      artifact.code = loaded.code;
      if (loaded.valid)
      {
        artifact.generation = loaded.document.envelope.generation;
        documentOut = loaded.document;
        validOut = true;
      }
      else if (!loaded.status.Diagnostics().empty())
      {
        const Core::Diagnostic& diagnostic = loaded.status.Diagnostics().front();
        AddInspectionDiagnostic(inspection, options.limits, diagnostic.category, diagnostic.code, diagnostic.message);
      }
    }
    inspection.artifacts.push_back(std::move(artifact));
  };
  std::optional<SaveDocument> currentDocument;
  std::optional<SaveDocument> previousDocument;
  addArtifact("current", directory / std::string(CurrentSaveFileName), inspection.hasCurrent, inspection.currentValid,
              currentDocument);
  addArtifact("previous", directory / std::string(PreviousSaveFileName), inspection.hasPrevious,
              inspection.previousValid, previousDocument);
  if (currentDocument.has_value())
  {
    inspection.generation = currentDocument->envelope.generation;
    inspection.campaignID = currentDocument->envelope.campaignID;
    inspection.profileName = currentDocument->envelope.profileName;
    inspection.profileVersion = currentDocument->envelope.profileVersion;
    inspection.contentRevision = currentDocument->envelope.contentRevision;
    int lstatError = 0;
    const FileInfo info = LstatPath(directory / std::string(CurrentSaveFileName), lstatError);
    if (lstatError == 0)
      inspection.sizeBytes = info.size;
  }
  std::sort(inspection.artifacts.begin(), inspection.artifacts.end(),
            [](const SlotArtifactInfo& first, const SlotArtifactInfo& second)
            {
              if (first.kind != second.kind)
                return first.kind < second.kind;
              return first.name < second.name;
            });
  out = std::move(inspection);
  return Core::Status::Ok();
}

Core::Status RecoverSlot(const std::filesystem::path& root, const Content::ContentID& campaignID, std::string_view slot,
                         RecoveryReport& outReport, const StorageOptions& options)
{
  std::filesystem::path directory;
  if (Core::Status status = EnsureSlotHierarchy(root, campaignID, slot, false, directory); !status.IsOk())
  {
    RecoveryReport report;
    CopyStatusDiagnostic(report, options.limits, status);
    outReport = std::move(report);
    return status;
  }
  SlotLock lock;
  if (Core::Status status = lock.Acquire(directory); !status.IsOk())
  {
    RecoveryReport report;
    CopyStatusDiagnostic(report, options.limits, status);
    outReport = std::move(report);
    return status;
  }
  RecoveryReport report;
  bool exceeded = false;
  const std::vector<std::filesystem::path> stages =
    ListStagingFiles(directory, options.limits.maxRecoveryArtifacts, exceeded);
  if (exceeded)
  {
    const Core::Status status = StorageError(Core::ErrorCategory::ResourceExhausted, "save.limit_exceeded",
                                             "Staging artifact count exceeds configured recovery limit");
    CopyStatusDiagnostic(report, options.limits, status);
    outReport = std::move(report);
    return status;
  }
  for (const std::filesystem::path& stage : stages)
    report.artifacts.push_back(stage.filename().string());
  const std::filesystem::path currentPath = directory / std::string(CurrentSaveFileName);
  const std::filesystem::path previousPath = directory / std::string(PreviousSaveFileName);
  LoadedArtifact current = LoadArtifact(currentPath, campaignID, options.limits);
  LoadedArtifact previous = LoadArtifact(previousPath, campaignID, options.limits);
  if ((current.exists && current.symlink) || (previous.exists && previous.symlink))
  {
    const Core::Status status = StorageError(Core::ErrorCategory::Validation, "save.symlink_refused",
                                             "Slot recovery refuses symbolic-link current or previous save");
    CopyStatusDiagnostic(report, options.limits, status);
    outReport = std::move(report);
    return status;
  }
  if (current.exists && !current.valid)
    AddRecoveryDiagnostic(report, options.limits, Core::ErrorCategory::Validation, current.code,
                          "Active save artifact did not validate during recovery");
  if (previous.exists && !previous.valid)
    AddRecoveryDiagnostic(report, options.limits, Core::ErrorCategory::Validation, previous.code,
                          "Previous save artifact did not validate during recovery");

  if (current.valid && previous.valid &&
      (previous.document.envelope.generation > current.document.envelope.generation ||
       (previous.document.envelope.generation == current.document.envelope.generation && previous.raw != current.raw)))
  {
    const Core::Status status = StorageError(Core::ErrorCategory::Refused, "save.recovery_ambiguous",
                                             "Valid current and previous saves have ambiguous generation ordering");
    CopyStatusDiagnostic(report, options.limits, status);
    outReport = std::move(report);
    return status;
  }

  if (current.valid)
  {
    std::size_t removed = 0;
    std::string cleanupCode;
    report.generation = current.document.envelope.generation;
    if (Core::Status cleanupStatus = CleanupStaging(directory, options, removed, cleanupCode); !cleanupStatus.IsOk())
    {
      report.cleanupComplete = false;
      CopyStatusDiagnostic(report, options.limits, cleanupStatus);
      outReport = std::move(report);
      return cleanupStatus;
    }
    if (removed > 0u)
    {
      report.action = RecoveryReport::Action::CleanedStaging;
      report.recovered = true;
    }
    outReport = std::move(report);
    return Core::Status::Ok();
  }

  if (previous.valid)
  {
    std::filesystem::path stagePath;
    if (Core::Status status = WriteRecoveryStaging(directory, previous.raw, options, stagePath); !status.IsOk())
    {
      report.publication = NotCommittedResult(status, previous.valid);
      CopyStatusDiagnostic(report, options.limits, status);
      outReport = std::move(report);
      return status;
    }
    std::string stageRaw;
    SaveDocument stageDocument;
    std::string stageFailure;
    if (Core::Status status =
          ParseSlotSave(stagePath, campaignID, options.limits, stageDocument, stageRaw, stageFailure);
        !status.IsOk() || !(stageDocument == previous.document))
    {
      BestEffortUnlink(stagePath);
      const Core::Status invalid = StorageError(Core::ErrorCategory::Validation, "save.invalid_staged_data",
                                                "Recovery staging validation failed; previous remains recoverable");
      report.publication = NotCommittedResult(invalid, previous.valid);
      CopyStatusDiagnostic(report, options.limits, invalid);
      outReport = std::move(report);
      return invalid;
    }
    const bool failRename = options.faults.fault == StorageFault::PublishRename;
    if (failRename || ::rename(stagePath.c_str(), currentPath.c_str()) != 0)
    {
      const int renameError = failRename ? 0 : errno;
      BestEffortUnlink(stagePath);
      const Core::Status failed = StorageError(Core::ErrorCategory::Refused, "save.publish_failed",
                                               failRename ? "Injected recovery publication rename failure"
                                                          : "Cannot publish recovered save: " + ErrnoText(renameError));
      report.publication = NotCommittedResult(failed, previous.valid);
      CopyStatusDiagnostic(report, options.limits, failed);
      outReport = std::move(report);
      return failed;
    }
    report.action = RecoveryReport::Action::PromotedPrevious;
    report.recovered = true;
    report.generation = previous.document.envelope.generation;
    report.publication.boundaryCrossed = true;
    report.publication.generation = previous.document.envelope.generation;
    report.publication.previousRecoverable = previous.valid;
    report.publication.retryMayPublishAnotherGeneration = false;
    bool syncUnsupported = false;
    Core::Status syncStatus =
      FsyncDirectory(directory, options.faults.fault == StorageFault::DirectorySync,
                     options.faults.fault == StorageFault::DirectorySyncUnsupported, syncUnsupported);
    report.publication.status = syncStatus;
    if (!syncStatus.IsOk())
    {
      report.publication.disposition = PublicationDisposition::CommittedSynchronizationFailed;
      report.publication.synchronization = PublicationSyncOutcome::Failed;
      report.publication.recoveryRecommended = true;
      CopyStatusDiagnostic(report, options.limits, syncStatus);
      outReport = std::move(report);
      return syncStatus;
    }
    if (syncUnsupported)
    {
      report.publication.disposition = PublicationDisposition::CommittedSynchronizationUnsupported;
      report.publication.synchronization = PublicationSyncOutcome::Unsupported;
    }
    else
    {
      report.publication.disposition = PublicationDisposition::CommittedSynchronized;
      report.publication.synchronization = PublicationSyncOutcome::Complete;
    }
    std::size_t removed = 0;
    std::string cleanupCode;
    if (Core::Status cleanupStatus = CleanupStaging(directory, options, removed, cleanupCode); !cleanupStatus.IsOk())
    {
      report.cleanupComplete = false;
      CopyStatusDiagnostic(report, options.limits, cleanupStatus);
      outReport = std::move(report);
      return cleanupStatus;
    }
    outReport = std::move(report);
    return Core::Status::Ok();
  }

  bool validStaging = false;
  for (const std::filesystem::path& stage : stages)
  {
    LoadedArtifact artifact = LoadArtifact(stage, campaignID, options.limits);
    if (artifact.valid)
      validStaging = true;
  }
  if (current.exists || previous.exists || validStaging)
  {
    const Core::Status status =
      validStaging ? StorageError(Core::ErrorCategory::Refused, "save.uncommitted_staging_only",
                                  "Only uncommitted staging data is valid; staging is not promoted into active state")
                   : StorageError(Core::ErrorCategory::Refused, "save.no_valid_save",
                                  "Slot contains no valid current or previous save; artifacts were left untouched");
    CopyStatusDiagnostic(report, options.limits, status);
    outReport = std::move(report);
    return status;
  }
  const Core::Status status =
    StorageError(Core::ErrorCategory::Refused, "save.missing_save", "Save slot contains no save artifacts");
  CopyStatusDiagnostic(report, options.limits, status);
  outReport = std::move(report);
  return status;
}

} // namespace CT::Persistence
