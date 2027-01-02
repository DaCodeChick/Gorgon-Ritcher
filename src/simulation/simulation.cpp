#include <ct/core/hash.hpp>
#include <ct/core/text.hpp>
#include <ct/sim/simulation.hpp>

#include <utility>

namespace CT::Sim
{

namespace
{

const char* LifecycleName(bool created, bool stopped, bool paused) noexcept
{
  if (created)
    return "created";
  if (stopped)
    return "stopped";
  if (paused)
    return "paused";
  return "running";
}

} // namespace

SimulationContext::SimulationContext(Simulation& simulation, Tick tickIndex, SimulationPhase phase) noexcept
    : simulation_(simulation), tickIndex_(tickIndex), phase_(phase)
{
}

Tick SimulationContext::TickIndex() const noexcept
{
  return tickIndex_;
}

SimulationPhase SimulationContext::Phase() const noexcept
{
  return phase_;
}

EntityStore& SimulationContext::Entities() noexcept
{
  return simulation_.entities_;
}

const EntityStore& SimulationContext::Entities() const noexcept
{
  return simulation_.entities_;
}

SyntheticState& SimulationContext::State() noexcept
{
  return simulation_.state_;
}

const SyntheticState& SimulationContext::State() const noexcept
{
  return simulation_.state_;
}

Core::Status SimulationContext::DrawU64(std::string_view stream, std::uint64_t& out)
{
  const Core::Status status = simulation_.rng_.NextU64(stream, out);
  if (!status)
    return status;
  simulation_.AppendTraceRNGDraw(phase_, stream, std::nullopt);
  return Core::Status::Ok();
}

Core::Status SimulationContext::DrawBounded(std::string_view stream, std::uint64_t bound, std::uint64_t& out)
{
  const Core::Status status = simulation_.rng_.NextBounded(stream, bound, out);
  if (!status)
    return status;
  simulation_.AppendTraceRNGDraw(phase_, stream, bound);
  return Core::Status::Ok();
}

Core::Status SimulationContext::StageHandover(SyntheticHandover handover)
{
  if (phase_ != SimulationPhase::Prepare)
    return Core::Status::Error(Core::ErrorCategory::Refused, "state.handover_phase",
                               "Handover can only be staged in the prepare phase");
  if (handover.fromTick != tickIndex_)
    return Core::Status::Error(Core::ErrorCategory::Validation, "state.handover_tick_mismatch",
                               "Handover source tick does not match the current logical tick");
  if (handover.sequence == 0)
    return Core::Status::Error(Core::ErrorCategory::Validation, "state.handover_invalid",
                               "Handover sequence must not be zero");
  if (simulation_.pendingHandover_.has_value())
    return Core::Status::Error(Core::ErrorCategory::Refused, "state.handover_pending",
                               "A handover is already pending for this tick");

  simulation_.pendingHandover_ = handover;
  simulation_.AppendTraceHandover(TraceEventKind::HandoverStaged, phase_, handover);
  return Core::Status::Ok();
}

Core::Status SimulationContext::ConsumeHandover(SyntheticHandover& out)
{
  if (phase_ != SimulationPhase::Simulate)
    return Core::Status::Error(Core::ErrorCategory::Refused, "state.handover_phase",
                               "Handover can only be consumed in the simulate phase");
  if (!simulation_.pendingHandover_.has_value())
    return Core::Status::Error(Core::ErrorCategory::Validation, "state.no_handover",
                               "No handover is pending for this tick");

  const SyntheticHandover handover = *simulation_.pendingHandover_;
  simulation_.pendingHandover_.reset();
  out = handover;
  simulation_.AppendTraceHandover(TraceEventKind::HandoverConsumed, phase_, handover);
  return Core::Status::Ok();
}

void SimulationContext::Observe(std::string_view label, std::int64_t value)
{
  simulation_.AppendTraceEvent(TraceEventKind::Observation, phase_, label, value);
}

bool SimulationContext::TracingEnabled() const noexcept
{
  return simulation_.traceOptions_.enabled;
}

void SimulationContext::Record(TraceEventKind kind, std::string_view label, std::int64_t value)
{
  simulation_.AppendTraceEvent(kind, phase_, label, value);
}

Simulation::Simulation() = default;

Simulation::~Simulation()
{
  static_cast<void>(Shutdown());
}

bool Simulation::TraceAppendAllowed() noexcept
{
  if (!traceOptions_.enabled)
    return false;
  if (traceOptions_.maxEvents != 0 && trace_.size() >= traceOptions_.maxEvents)
  {
    ++traceDropped_;
    return false;
  }
  return true;
}

void Simulation::PushTraceEvent(TraceEventKind kind, std::optional<SimulationPhase> phase, std::string label,
                                std::int64_t value)
{
  TraceEvent event;
  event.sequence = nextTraceSequence_;
  ++nextTraceSequence_;
  event.tick = clock_.CurrentTick();
  event.phase = phase;
  event.kind = kind;
  event.label = std::move(label);
  event.value = value;
  trace_.push_back(std::move(event));
}

void Simulation::AppendTraceEvent(TraceEventKind kind, std::optional<SimulationPhase> phase, std::string_view label,
                                  std::int64_t value)
{
  if (!TraceAppendAllowed())
    return;
  PushTraceEvent(kind, phase, std::string(label), value);
}

void Simulation::AppendTraceRNGDraw(SimulationPhase phase, std::string_view stream, std::optional<std::uint64_t> bound)
{
  if (!TraceAppendAllowed())
    return;
  std::string label;
  if (bound.has_value())
  {
    label += stream;
    label += ":bounded:";
    label += std::to_string(*bound);
  }
  else
  {
    label = std::string(stream);
  }
  PushTraceEvent(TraceEventKind::RNGDraw, phase, std::move(label), 0);
}

void Simulation::AppendTraceHandover(TraceEventKind kind, SimulationPhase phase, const SyntheticHandover& handover)
{
  if (!TraceAppendAllowed())
    return;
  std::string label;
  label += std::to_string(handover.fromTick);
  label += ':';
  label += std::to_string(handover.sequence);
  PushTraceEvent(kind, phase, std::move(label), handover.value);
}

Core::Status Simulation::RegisterSystem(SimulationPhase phase, std::string name, SystemFn system)
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Systems cannot be registered while a tick is executing");
  if (lifecycle_ != Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.registration_closed",
                               "Systems must be registered before simulation initialization");
  if (name.empty() || !system)
    return Core::Status::Error(Core::ErrorCategory::Validation, "simulation.invalid_system",
                               "A system requires a non-empty name and callable");
  for (const auto& phaseSystems : systems_)
  {
    for (const SystemEntry& entry : phaseSystems)
      if (entry.name == name)
        return Core::Status::Error(Core::ErrorCategory::Validation, "simulation.duplicate_system",
                                   "A system with this name is already registered: " + name);
  }

  systems_[PhaseIndex(phase)].push_back(SystemEntry{phase, std::move(name), std::move(system)});
  ++systemCount_;
  return Core::Status::Ok();
}

std::size_t Simulation::RegisteredSystemCount() const noexcept
{
  return systemCount_;
}

Core::Status Simulation::AddRNGStream(std::string name, std::uint64_t seed)
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "RNG streams cannot be added while a tick is executing");
  if (lifecycle_ != Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.registration_closed",
                               "RNG streams must be registered before simulation initialization");
  return rng_.AddStream(std::move(name), seed);
}

Core::Status Simulation::Initialize(std::shared_ptr<const Content::ResolvedContent> content,
                                    std::int64_t initialCounter)
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Simulation cannot be initialized during a tick");
  if (lifecycle_ == Lifecycle::Stopped)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.stopped", "Simulation has been stopped");
  if (lifecycle_ != Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.already_initialized",
                               "Simulation is already initialized");
  if (content == nullptr)
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.missing", "Resolved content must not be null");
  if (content->Revision().empty())
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.empty_revision",
                               "Resolved content revision must not be empty");

  content_ = std::move(content);
  state_ = SyntheticState(initialCounter);
  clock_.Restore(0);
  trace_.clear();
  traceDropped_ = 0;
  nextTraceSequence_ = 0;
  pendingHandover_.reset();
  lifecycle_ = Lifecycle::Running;
  return Core::Status::Ok();
}

Core::Status Simulation::AdvanceTick()
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Simulation cannot advance reentrantly");
  if (lifecycle_ == Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.not_initialized",
                               "Simulation must be initialized before advancing time");
  if (lifecycle_ == Lifecycle::Stopped)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.stopped",
                               "Stopped simulation cannot advance time");
  if (lifecycle_ == Lifecycle::Paused)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.paused",
                               "Paused simulation cannot advance time");
  if (clock_.CurrentTick() == MaxTick)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "time.tick_overflow",
                               "Logical tick counter is exhausted");

  // Ordinary successful ticks perform no full-state snapshot or rollback copy.
  // Returned errors and thrown exceptions leave partial semantic mutations and
  // retained trace events in place; the clock advances only on success. The
  // guard always clears active execution state and any pending handover.
  executingTick_ = true;
  const TickExecutionGuard guard(*this);
  const Tick tickIndex = clock_.CurrentTick();
  AppendTraceEvent(TraceEventKind::TickStarted, std::nullopt, "tick", 0);

  constexpr SimulationPhase Phases[] = {SimulationPhase::Prepare, SimulationPhase::Simulate, SimulationPhase::Finalize};
  for (const SimulationPhase phase : Phases)
  {
    AppendTraceEvent(TraceEventKind::PhaseStarted, phase, ToString(phase), 0);
    for (SystemEntry& entry : systems_[PhaseIndex(phase)])
    {
      SimulationContext context(*this, tickIndex, phase);
      const Core::Status status = entry.system(context);
      if (!status)
        return status;
      AppendTraceEvent(TraceEventKind::SystemExecuted, phase, entry.name, 0);
    }
  }

  if (pendingHandover_.has_value())
    return Core::Status::Error(Core::ErrorCategory::Validation, "state.handover_unconsumed",
                               "A staged handover was not consumed during the tick");

  AppendTraceEvent(TraceEventKind::TickCompleted, std::nullopt, "tick", 0);
  return clock_.Advance();
}

void Simulation::RecordTraceEvent(TraceEventKind kind, std::string_view label, std::int64_t value)
{
  AppendTraceEvent(kind, std::nullopt, label, value);
}

Core::Status Simulation::CreateEntity(EntityID& out)
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Entities cannot be created during a tick");
  if (lifecycle_ == Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.not_initialized",
                               "Simulation must be initialized before creating entities");
  if (lifecycle_ == Lifecycle::Stopped)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.stopped",
                               "Stopped simulation cannot create entities");
  return entities_.Create(out);
}

Core::Status Simulation::DestroyEntity(EntityID id)
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Entities cannot be destroyed during a tick");
  if (lifecycle_ == Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.not_initialized",
                               "Simulation must be initialized before destroying entities");
  if (lifecycle_ == Lifecycle::Stopped)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.stopped",
                               "Stopped simulation cannot destroy entities");
  return entities_.Destroy(id);
}

Core::Status Simulation::SetEntityPayload(EntityID id, EntityPayload payload)
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Entity payloads cannot be changed during a tick through this interface");
  if (lifecycle_ == Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.not_initialized",
                               "Simulation must be initialized before changing entity payloads");
  if (lifecycle_ == Lifecycle::Stopped)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.stopped",
                               "Stopped simulation cannot change entity payloads");
  return entities_.SetPayload(id, payload);
}

Core::Status Simulation::Pause()
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Simulation cannot pause during a tick");
  if (lifecycle_ == Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.not_initialized",
                               "Simulation must be initialized before pausing");
  if (lifecycle_ == Lifecycle::Stopped)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.stopped", "Stopped simulation cannot pause");
  if (lifecycle_ == Lifecycle::Paused)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.already_paused",
                               "Simulation is already paused");
  lifecycle_ = Lifecycle::Paused;
  return Core::Status::Ok();
}

Core::Status Simulation::Resume()
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Simulation cannot resume during a tick");
  if (lifecycle_ == Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.not_initialized",
                               "Simulation must be initialized before resuming");
  if (lifecycle_ == Lifecycle::Stopped)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.stopped", "Stopped simulation cannot resume");
  if (lifecycle_ != Lifecycle::Paused)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.not_paused", "Simulation is not paused");
  lifecycle_ = Lifecycle::Running;
  return Core::Status::Ok();
}

Core::Status Simulation::Shutdown()
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Simulation cannot shut down during a tick");
  if (lifecycle_ == Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.not_initialized",
                               "Simulation must be initialized before shutdown");
  if (lifecycle_ == Lifecycle::Stopped)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.stopped", "Simulation is already stopped");
  pendingHandover_.reset();
  lifecycle_ = Lifecycle::Stopped;
  return Core::Status::Ok();
}

Core::Status Simulation::ConfigureTrace(TraceOptions options)
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Trace configuration cannot change during a tick");
  traceOptions_ = options;
  trace_.clear();
  traceDropped_ = 0;
  return Core::Status::Ok();
}

Core::Status Simulation::ClearTrace()
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Trace cannot be cleared during a tick");
  trace_.clear();
  traceDropped_ = 0;
  return Core::Status::Ok();
}

const TraceOptions& Simulation::GetTraceOptions() const noexcept
{
  return traceOptions_;
}

std::size_t Simulation::TraceDropped() const noexcept
{
  return traceDropped_;
}

bool Simulation::IsInitialized() const noexcept
{
  return lifecycle_ == Lifecycle::Running || lifecycle_ == Lifecycle::Paused;
}

bool Simulation::IsPaused() const noexcept
{
  return lifecycle_ == Lifecycle::Paused;
}

bool Simulation::IsStopped() const noexcept
{
  return lifecycle_ == Lifecycle::Stopped;
}

bool Simulation::IsRunning() const noexcept
{
  return lifecycle_ == Lifecycle::Running;
}

Tick Simulation::CurrentTick() const noexcept
{
  return clock_.CurrentTick();
}

const Content::ResolvedContent* Simulation::ResolvedContent() const noexcept
{
  return content_.get();
}

const EntityStore& Simulation::Entities() const noexcept
{
  return entities_;
}

const RNGService& Simulation::RNG() const noexcept
{
  return rng_;
}

const SyntheticState& Simulation::State() const noexcept
{
  return state_;
}

const std::vector<TraceEvent>& Simulation::Trace() const noexcept
{
  return trace_;
}

std::string Simulation::TraceText() const
{
  return CT::Sim::TraceText(trace_);
}

std::uint64_t Simulation::TraceFingerprint() const
{
  return CT::Sim::TraceFingerprint(trace_);
}

std::uint64_t Simulation::StateFingerprint() const
{
  std::string canonical;
  canonical += "ct-state-v2\n";
  canonical += "content=";
  if (content_ != nullptr)
    Core::AppendCanonicalText(canonical, content_->Revision());
  canonical += '\n';
  canonical += "tick=";
  canonical += std::to_string(clock_.CurrentTick());
  canonical += '\n';
  canonical += "mode=";
  canonical +=
    LifecycleName(lifecycle_ == Lifecycle::Created, lifecycle_ == Lifecycle::Stopped, lifecycle_ == Lifecycle::Paused);
  canonical += '\n';

  const std::vector<RNGStreamSnapshot> rngSnapshot = rng_.Capture();
  canonical += "rng_count=";
  canonical += std::to_string(rngSnapshot.size());
  canonical += '\n';
  for (const RNGStreamSnapshot& entry : rngSnapshot)
  {
    canonical += "rng name=";
    Core::AppendCanonicalText(canonical, entry.name);
    canonical += " seed=";
    canonical += HexU64(entry.seed);
    canonical += " state=";
    canonical += HexU64(entry.state);
    canonical += '\n';
  }

  const EntityStoreSnapshot entitySnapshot = entities_.Capture();
  canonical += "entity_record_version=";
  canonical += std::to_string(entitySnapshot.version);
  canonical += '\n';
  canonical += "entity_count=";
  canonical += std::to_string(entitySnapshot.records.size());
  canonical += '\n';
  for (const EntitySnapshotRecord& record : entitySnapshot.records)
  {
    canonical += "entity payload=";
    if (record.payload.has_value())
    {
      canonical += "tag:";
      canonical += HexU64(record.payload->tag);
      canonical += ":value:";
      canonical += std::to_string(record.payload->value);
    }
    else
    {
      canonical += "none";
    }
    canonical += '\n';
  }

  const SyntheticStateSnapshot stateSnapshot = state_.Capture();
  canonical += "state counter=";
  canonical += std::to_string(stateSnapshot.counter);
  canonical += " updates=";
  canonical += std::to_string(stateSnapshot.updates);
  canonical += '\n';
  return Core::FNV1a64(canonical);
}

Core::Status Simulation::Snapshot(SimulationSnapshot& out) const
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Simulation cannot be snapshotted during a tick");
  if (lifecycle_ == Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.not_initialized",
                               "Simulation must be initialized before snapshot");
  if (lifecycle_ == Lifecycle::Stopped)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.stopped",
                               "Stopped simulation cannot be snapshotted");

  SimulationSnapshot result;
  result.contentRevision = content_->Revision();
  result.completedTicks = clock_.CurrentTick();
  result.paused = lifecycle_ == Lifecycle::Paused;
  result.entities = entities_.Capture();
  result.rngStreams = rng_.Capture();
  result.state = state_.Capture();
  result.nextTraceSequence = nextTraceSequence_;
  out = std::move(result);
  return Core::Status::Ok();
}

Core::Status Simulation::Restore(const SimulationSnapshot& snapshot)
{
  if (executingTick_)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.reentrant",
                               "Simulation cannot restore a snapshot during a tick");
  if (lifecycle_ == Lifecycle::Created)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.not_initialized",
                               "Simulation must be initialized before snapshot restore");
  if (lifecycle_ == Lifecycle::Stopped)
    return Core::Status::Error(Core::ErrorCategory::Refused, "simulation.stopped",
                               "Stopped simulation cannot restore a snapshot");
  if (content_ == nullptr || snapshot.contentRevision != content_->Revision())
    return Core::Status::Error(Core::ErrorCategory::Validation, "snapshot.content_mismatch",
                               "Snapshot content revision does not match this simulation");

  const Core::Status rngValidation = rng_.ValidateSnapshot(snapshot.rngStreams);
  if (!rngValidation)
    return rngValidation;
  const Core::Status entityValidation = entities_.ValidateSnapshot(snapshot.entities);
  if (!entityValidation)
    return entityValidation;

  // Validation completed before mutation. A successful entity restore advances
  // the entity-store restoration epoch, invalidating all earlier handles. An
  // allocation failure while mutating propagates and leaves fail-stop partial
  // state for the caller to discard; no rollback failure is swallowed.
  const Core::Status entityRestore = entities_.Restore(snapshot.entities);
  if (!entityRestore)
    return entityRestore;
  const Core::Status rngRestore = rng_.Restore(snapshot.rngStreams);
  if (!rngRestore)
    return rngRestore;

  clock_.Restore(snapshot.completedTicks);
  state_.Restore(snapshot.state);
  lifecycle_ = snapshot.paused ? Lifecycle::Paused : Lifecycle::Running;
  pendingHandover_.reset();
  trace_.clear();
  traceDropped_ = 0;
  nextTraceSequence_ = snapshot.nextTraceSequence;
  return Core::Status::Ok();
}

} // namespace CT::Sim
