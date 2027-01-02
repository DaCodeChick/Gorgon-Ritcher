#include "provenance.hpp"
#include "test_m10_support.hpp"

#include <ct/core/status.hpp>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace
{

using CT::Conversion::ConversionLimits;
using CT::Conversion::ConversionOutcome;
using CT::Conversion::ConversionReport;
using CT::Conversion::ROMReader;
using CT::Conversion::ROMRevisionSpec;
using CT::Conversion::SemanticModel;
using CT::Core::ErrorCategory;
using CT::Core::Status;

std::uint64_t NowMicros()
{
  return static_cast<std::uint64_t>(
    std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::map<std::string, std::string> ReadTree(const std::filesystem::path& root)
{
  std::map<std::string, std::string> files;
  for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(root))
    if (entry.is_regular_file())
    {
      std::ifstream input(entry.path(), std::ios::binary);
      std::string content;
      input.seekg(0, std::ios::end);
      const std::streamoff length = input.tellg();
      input.seekg(0, std::ios::beg);
      if (length > 0)
      {
        content.resize(static_cast<std::size_t>(length));
        input.read(content.data(), length);
      }
      files[std::filesystem::relative(entry.path(), root).generic_string()] = std::move(content);
    }
  return files;
}

void PrintUsage(std::ostream& out)
{
  out << "Usage: gorgon-ritcher-m10-budget [--rom PATH]\n";
}

std::uint64_t PeakResidentValue()
{
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage) != 0)
    return 0;
  return static_cast<std::uint64_t>(usage.ru_maxrss);
}

} // namespace

int main(int argc, char** argv)
{
  std::string romPath;
  for (int index = 1; index < argc; ++index)
  {
    const std::string argument = argv[index];
    if (argument == "--help" || argument == "-h")
    {
      PrintUsage(std::cout);
      return 0;
    }
    if (argument == "--rom" && index + 1 < argc)
    {
      romPath = argv[++index];
      continue;
    }
    std::cerr << "gorgon-ritcher-m10-budget: unknown or incomplete argument\n";
    PrintUsage(std::cerr);
    return 2;
  }

  const std::filesystem::path temporaryRoot =
    std::filesystem::temp_directory_path() / ("ct_m10_budget_" + std::to_string(static_cast<long long>(::getpid())));
  std::error_code cleanupError;
  std::filesystem::remove_all(temporaryRoot, cleanupError);
  std::filesystem::create_directories(temporaryRoot, cleanupError);
  if (cleanupError)
  {
    std::cerr << "gorgon-ritcher-m10-budget: cannot create temporary directory\n";
    return 1;
  }

  const auto runSynthetic = [&]()
  {
    const std::uint64_t buildStart = NowMicros();
    const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImage();
    const std::uint64_t buildElapsed = NowMicros() - buildStart;
    const ROMRevisionSpec spec = CT::ConversionTest::MakeSyntheticSpec(image);
    const std::span<const ROMRevisionSpec> catalog(&spec, 1u);
    ConversionLimits limits;

    const std::uint64_t identifyStart = NowMicros();
    const CT::Conversion::RevisionIdentification identification =
      CT::Conversion::IdentifyROMBytes(image.bytes, catalog);
    const std::uint64_t identifyElapsed = NowMicros() - identifyStart;
    std::cout << "m10-budget synthetic-fixture bytes=" << image.bytes.size() << " micros=" << buildElapsed << "\n";
    std::cout << "m10-budget synthetic-identification supported=" << (identification.supported ? 1 : 0)
              << " micros=" << identifyElapsed << "\n";

    ROMReader reader;
    const std::uint64_t readerStart = NowMicros();
    const Status readerStatus = ROMReader::Create(image.bytes, limits, reader);
    const std::uint64_t readerElapsed = NowMicros() - readerStart;
    std::cout << "m10-budget bounded-reader ok=" << (readerStatus ? 1 : 0) << " bytes=" << image.bytes.size()
              << " micros=" << readerElapsed << "\n";

    std::vector<std::uint8_t> decoded;
    std::size_t consumed = 0;
    const std::uint64_t decompressStart = NowMicros();
    const Status decompressStatus = CT::Conversion::DecompressAt(reader, 0xF00000u, limits, decoded, consumed);
    const std::uint64_t decompressElapsed = NowMicros() - decompressStart;
    std::cout << "m10-budget decompression ok=" << (decompressStatus ? 1 : 0) << " decoded=" << decoded.size()
              << " consumed=" << consumed << " micros=" << decompressElapsed << "\n";

    SemanticModel model;
    ConversionReport report;
    report.revisionSHA256 = identification.sha256;
    report.converterVersion = std::string(CT::Conversion::ConverterVersion);
    const std::uint64_t extractStart = NowMicros();
    const Status extractStatus = CT::Conversion::ExtractSemantics(reader, limits, model, report);
    const std::uint64_t extractElapsed = NowMicros() - extractStart;
    std::cout << "m10-budget extraction ok=" << (extractStatus ? 1 : 0) << " places=" << model.places.size()
              << " layouts=" << model.layouts.size() << " texts=" << model.texts.size()
              << " scripts=" << model.scriptFunctions.size() << " enemies=" << model.enemies.size()
              << " songs=" << model.songs.size() << " effects=" << model.effects.size()
              << " palettes=" << model.palettes.size() << " diagnostics=" << report.diagnostics.size()
              << " micros=" << extractElapsed << "\n";

    std::map<std::string, std::string> files;
    const std::uint64_t emitStart = NowMicros();
    const Status emitStatus = CT::Conversion::EmitNativeContent(model, limits, report, files);
    const std::uint64_t emitElapsed = NowMicros() - emitStart;
    std::size_t emittedBytes = 0;
    for (const auto& [path, content] : files)
    {
      static_cast<void>(path);
      emittedBytes += content.size();
    }
    std::cout << "m10-budget emission ok=" << (emitStatus ? 1 : 0) << " files=" << files.size()
              << " bytes=" << emittedBytes << " provenance=" << report.provenance.size() << " micros=" << emitElapsed
              << "\n";

    std::string provenanceText;
    std::string coverageText;
    std::string diagnosticsText;
    const std::uint64_t metadataStart = NowMicros();
    const Status serializeStatus = CT::Conversion::SerializeProvenance(report, provenanceText);
    const Status coverageSerializeStatus = CT::Conversion::SerializeCoverage(report, coverageText);
    const Status diagnosticsSerializeStatus = CT::Conversion::SerializeDiagnostics(report, diagnosticsText);
    ConversionReport parsed;
    const Status provenanceParseStatus = CT::Conversion::ParseProvenance(provenanceText, limits, parsed);
    const Status coverageParseStatus = CT::Conversion::ParseCoverage(coverageText, limits, parsed);
    const Status diagnosticsParseStatus = CT::Conversion::ParseDiagnostics(diagnosticsText, limits, parsed);
    std::set<std::string> provenanceIDs;
    for (const CT::Conversion::ProvenanceEntry& entry : parsed.provenance)
      provenanceIDs.insert(entry.nativeID);
    const Status provenanceValidateStatus = CT::Conversion::ValidateProvenanceCoverage(parsed, provenanceIDs, limits);
    const std::uint64_t metadataElapsed = NowMicros() - metadataStart;
    const bool metadataOk = serializeStatus && coverageSerializeStatus && diagnosticsSerializeStatus &&
                            provenanceParseStatus && coverageParseStatus && diagnosticsParseStatus &&
                            provenanceValidateStatus;
    std::cout << "m10-budget provenance-validation ok=" << (metadataOk ? 1 : 0)
              << " provenance_bytes=" << provenanceText.size() << " coverage_bytes=" << coverageText.size()
              << " diagnostics_bytes=" << diagnosticsText.size() << " micros=" << metadataElapsed << "\n";

    const std::filesystem::path syntheticImagePath = temporaryRoot / "input" / "synthetic.bin";
    std::filesystem::create_directories(syntheticImagePath.parent_path());
    CT::ConversionTest::WriteFile(syntheticImagePath, image.bytes);
    const std::filesystem::path firstRoot = temporaryRoot / "first";
    const std::filesystem::path secondRoot = temporaryRoot / "second";
    ConversionOutcome firstOutcome;
    ConversionOutcome secondOutcome;
    const std::uint64_t convertStart = NowMicros();
    const Status firstConvert =
      CT::Conversion::ConvertROMToDirectory(syntheticImagePath, firstRoot, false, limits, firstOutcome, catalog);
    const std::uint64_t firstConvertElapsed = NowMicros() - convertStart;
    const std::uint64_t convertSecondStart = NowMicros();
    const Status secondConvert =
      CT::Conversion::ConvertROMToDirectory(syntheticImagePath, secondRoot, false, limits, secondOutcome, catalog);
    const std::uint64_t secondConvertElapsed = NowMicros() - convertSecondStart;
    const std::map<std::string, std::string> firstTree = ReadTree(firstRoot);
    const std::map<std::string, std::string> secondTree = ReadTree(secondRoot);
    const bool deterministic = firstTree == secondTree;
    std::size_t outputBytes = 0;
    for (const auto& [path, content] : firstTree)
    {
      static_cast<void>(path);
      outputBytes += content.size();
    }
    std::cout << "m10-budget synthetic-conversion ok=" << ((firstConvert && secondConvert) ? 1 : 0)
              << " deterministic=" << (deterministic ? 1 : 0) << " files=" << firstTree.size()
              << " bytes=" << outputBytes << " first_micros=" << firstConvertElapsed
              << " second_micros=" << secondConvertElapsed << " identities=" << firstOutcome.nativeIDs.size() << "\n";

    // Malformed stream rejection calibration.
    std::vector<std::uint8_t> malformed = image.bytes;
    malformed[0x300000u] = 0xFFu;
    malformed[0x300001u] = 0xFFu;
    ROMReader malformedReader;
    const Status malformedReaderStatus = ROMReader::Create(malformed, limits, malformedReader);
    const std::uint64_t rejectionStart = NowMicros();
    std::uint32_t rejectedCount = 0;
    for (std::uint32_t iteration = 0; iteration < 100u; ++iteration)
    {
      std::vector<std::uint8_t> rejected;
      std::size_t rejectedConsumed = 0;
      if (!CT::Conversion::DecompressAt(malformedReader, 0xF00000u, limits, rejected, rejectedConsumed))
        ++rejectedCount;
    }
    const std::uint64_t rejectionElapsed = NowMicros() - rejectionStart;
    std::cout << "m10-budget malformed-rejection ok=" << ((malformedReaderStatus && rejectedCount == 100u) ? 1 : 0)
              << " rejected=" << rejectedCount << " iterations=100 micros=" << rejectionElapsed << "\n";

    // Tight limit rejection calibration.
    ConversionLimits tight = limits;
    tight.maxOutputBytes = 100u;
    ConversionOutcome tightOutcome;
    const std::uint64_t tightStart = NowMicros();
    const Status tightStatus = CT::Conversion::ConvertROMToDirectory(syntheticImagePath, temporaryRoot / "tight", false,
                                                                     tight, tightOutcome, catalog);
    const std::uint64_t tightElapsed = NowMicros() - tightStart;
    const bool tightRejected = !tightStatus && !tightStatus.Diagnostics().empty() &&
                               tightStatus.Diagnostics().front().category == ErrorCategory::ResourceExhausted;
    std::cout << "m10-budget limit-rejection ok=" << (tightRejected ? 1 : 0) << " micros=" << tightElapsed
              << " code=" << (tightStatus.Diagnostics().empty() ? "none" : tightStatus.Diagnostics().front().code)
              << "\n";
    const bool allOk = firstConvert && secondConvert && deterministic && metadataOk && readerStatus &&
                       decompressStatus && extractStatus && emitStatus && firstOutcome.nativeIDs.size() > 0u;
    return allOk ? 0 : 1;
  };

  const bool syntheticOk = runSynthetic() == 0;

  if (!romPath.empty())
  {
    const std::uint64_t identifyStart = NowMicros();
    CT::Conversion::RevisionIdentification identification;
    const Status identifyStatus = CT::Conversion::IdentifyROMPath(romPath, identification);
    const std::uint64_t identifyElapsed = NowMicros() - identifyStart;
    std::cout << "m10-budget actual-identification ok=" << ((identifyStatus && identification.supported) ? 1 : 0)
              << " size=" << identification.size << " micros=" << identifyElapsed << "\n";
    CT::Conversion::ConversionOutcome identificationOutcome;
    const Status convertStatus = CT::Conversion::ConvertROMToDirectory(romPath, temporaryRoot / "actual", false,
                                                                       ConversionLimits{}, identificationOutcome);
    const auto& coverage = identificationOutcome.report.coverage;
    std::uint64_t convertedRecords = 0;
    std::uint64_t discoveredRecords = 0;
    for (const CT::Conversion::CoverageRow& row : coverage)
    {
      convertedRecords += row.converted;
      discoveredRecords += row.discovered;
    }
    const std::map<std::string, std::string> actualTree = ReadTree(temporaryRoot / "actual");
    std::uint64_t actualBytes = 0;
    for (const auto& [path, content] : actualTree)
    {
      static_cast<void>(path);
      actualBytes += content.size();
    }
    std::cout << "m10-budget actual-conversion ok=" << ((identifyStatus && convertStatus) ? 1 : 0)
              << " files=" << actualTree.size() << " bytes=" << actualBytes
              << " native_definitions=" << identificationOutcome.nativeIDs.size()
              << " provenance_records=" << identificationOutcome.report.provenance.size()
              << " diagnostics=" << identificationOutcome.report.diagnostics.size()
              << " coverage_rows=" << coverage.size() << " discovered_records=" << discoveredRecords
              << " converted_records=" << convertedRecords << "\n";
    const Status validateStatus =
      CT::Conversion::ValidateNativeContentRoot(temporaryRoot / "actual", ConversionLimits{}, identificationOutcome);
    std::cout << "m10-budget actual-validation ok=" << (validateStatus ? 1 : 0) << "\n";
  }

  std::cout << "m10-budget observed-maxrss-value=" << PeakResidentValue() << " note=platform_getrusage_ru_maxrss\n";
  std::cout << "m10-budget configured-limits input=" << ConversionLimits{}.maxInputBytes
            << " compressed_input=" << ConversionLimits{}.maxCompressedInputBytes
            << " decompressed=" << ConversionLimits{}.maxDecompressedBytes
            << " pointer_entries=" << ConversionLimits{}.maxPointerEntries
            << " family_records=" << ConversionLimits{}.maxFamilyRecords
            << " text_bytes=" << ConversionLimits{}.maxTextBytes
            << " script_instructions=" << ConversionLimits{}.maxScriptInstructions
            << " provenance=" << ConversionLimits{}.maxProvenanceRecords
            << " diagnostics=" << ConversionLimits{}.maxDiagnostics
            << " output_files=" << ConversionLimits{}.maxOutputFiles
            << " output_bytes=" << ConversionLimits{}.maxOutputBytes
            << " generated_source_bytes=" << ConversionLimits{}.maxGeneratedSourceBytes << "\n";

  std::filesystem::remove_all(temporaryRoot, cleanupError);
  if (!syntheticOk || cleanupError)
  {
    std::cerr << "gorgon-ritcher-m10-budget: measurement failed\n";
    return 1;
  }
  std::cout << "m10-budget: all measurements completed\n";
  return 0;
}
