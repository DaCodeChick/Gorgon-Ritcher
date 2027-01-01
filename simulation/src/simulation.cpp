#include <ct/sim/simulation.hpp>

#include <utility>

namespace ct::sim
{

namespace
{

constexpr std::uint64_t kFnvOffsetBasis = 0xCBF29CE484222325ULL;
constexpr std::uint64_t kFnvPrime = 0x100000001B3ULL;

void append_canonical_text(std::string& out, std::string_view text)
{
  constexpr char digits[] = "0123456789ABCDEF";
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    switch (character)
    {
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (value < 0x20u || value == 0x7Fu)
        {
          out += "\\x";
          out += digits[static_cast<std::size_t>((value >> 4) & 0x0Fu)];
          out += digits[static_cast<std::size_t>(value & 0x0Fu)];
        }
        else
        {
          out += character;
        }
        break;
    }
  }
}

std::uint64_t fnv1a64(std::string_view text)
{
  std::uint64_t hash = kFnvOffsetBasis;
  for (const char character : text)
  {
    hash ^= static_cast<std::uint64_t>(static_cast<unsigned char>(character));
    hash *= kFnvPrime;
  }
  return hash;
}

const char* lifecycle_name(bool created, bool stopped, bool paused) noexcept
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

SimulationContext::SimulationContext(Simulation& simulation, Tick tick_index, SimulationPhase phase) noexcept
    : simulation_(simulation), tick_index_(tick_index), phase_(phase)
{
}

Tick SimulationContext::tick_index() const noexcept
{
  return tick_index_;
}

SimulationPhase SimulationContext::phase() const noexcept
{
  return phase_;
}

EntityStore& SimulationContext::entities() noexcept
{
  return simulation_.entities_;
}

const EntityStore& SimulationContext::entities() const noexcept
{
  return simulation_.entities_;
}

SyntheticState& SimulationContext::state() noexcept
{
  return simulation_.state_;
}

const SyntheticState& SimulationContext::state() const noexcept
{
  return simulation_.state_;
}

core::Status SimulationContext::draw_u64(std::string_view stream, std::uint64_t& out)
{
  const core::Status status = simulation_.rng_.next_u64(stream, out);
  if (!status)
    return status;
  simulation_.append_trace_rng_draw(phase_, stream, std::nullopt);
  return core::Status::ok();
}

core::Status SimulationContext::draw_bounded(std::string_view stream, std::uint64_t bound, std::uint64_t& out)
{
  const core::Status status = simulation_.rng_.next_bounded(stream, bound, out);
  if (!status)
    return status;
  simulation_.append_trace_rng_draw(phase_, stream, bound);
  return core::Status::ok();
}

core::Status SimulationContext::stage_handover(SyntheticHandover handover)
{
  if (phase_ != SimulationPhase::prepare)
    return core::Status::error(core::ErrorCategory::refused, "state.handover_phase",
                               "Handover can only be staged in the prepare phase");
  if (handover.from_tick != tick_index_)
    return core::Status::error(core::ErrorCategory::validation, "state.handover_tick_mismatch",
                               "Handover source tick does not match the current logical tick");
  if (handover.sequence == 0)
    return core::Status::error(core::ErrorCategory::validation, "state.handover_invalid",
                               "Handover sequence must not be zero");
  if (simulation_.pending_handover_.has_value())
    return core::Status::error(core::ErrorCategory::refused, "state.handover_pending",
                               "A handover is already pending for this tick");

  simulation_.pending_handover_ = handover;
  simulation_.append_trace_handover(TraceEventKind::handover_staged, phase_, handover);
  return core::Status::ok();
}

core::Status SimulationContext::consume_handover(SyntheticHandover& out)
{
  if (phase_ != SimulationPhase::simulate)
    return core::Status::error(core::ErrorCategory::refused, "state.handover_phase",
                               "Handover can only be consumed in the simulate phase");
  if (!simulation_.pending_handover_.has_value())
    return core::Status::error(core::ErrorCategory::validation, "state.no_handover",
                               "No handover is pending for this tick");

  const SyntheticHandover handover = *simulation_.pending_handover_;
  simulation_.pending_handover_.reset();
  out = handover;
  simulation_.append_trace_handover(TraceEventKind::handover_consumed, phase_, handover);
  return core::Status::ok();
}

void SimulationContext::observe(std::string_view label, std::int64_t value)
{
  simulation_.append_trace_event(TraceEventKind::observation, phase_, label, value);
}

bool SimulationContext::tracing_enabled() const noexcept
{
  return simulation_.trace_options_.enabled;
}

void SimulationContext::record(TraceEventKind kind, std::string_view label, std::int64_t value)
{
  simulation_.append_trace_event(kind, phase_, label, value);
}

Simulation::Simulation() = default;

Simulation::~Simulation()
{
  static_cast<void>(shutdown());
}

bool Simulation::trace_append_allowed() noexcept
{
  if (!trace_options_.enabled)
    return false;
  if (trace_options_.max_events != 0 && trace_.size() >= trace_options_.max_events)
  {
    ++trace_dropped_;
    return false;
  }
  return true;
}

void Simulation::push_trace_event(TraceEventKind kind, std::optional<SimulationPhase> phase, std::string label,
                                  std::int64_t value)
{
  TraceEvent event;
  event.sequence = next_trace_sequence_;
  ++next_trace_sequence_;
  event.tick = clock_.current_tick();
  event.phase = phase;
  event.kind = kind;
  event.label = std::move(label);
  event.value = value;
  trace_.push_back(std::move(event));
}

void Simulation::append_trace_event(TraceEventKind kind, std::optional<SimulationPhase> phase, std::string_view label,
                                    std::int64_t value)
{
  if (!trace_append_allowed())
    return;
  push_trace_event(kind, phase, std::string(label), value);
}

void Simulation::append_trace_rng_draw(SimulationPhase phase, std::string_view stream,
                                       std::optional<std::uint64_t> bound)
{
  if (!trace_append_allowed())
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
  push_trace_event(TraceEventKind::rng_draw, phase, std::move(label), 0);
}

void Simulation::append_trace_handover(TraceEventKind kind, SimulationPhase phase, const SyntheticHandover& handover)
{
  if (!trace_append_allowed())
    return;
  std::string label;
  label += std::to_string(handover.from_tick);
  label += ':';
  label += std::to_string(handover.sequence);
  push_trace_event(kind, phase, std::move(label), handover.value);
}

core::Status Simulation::register_system(SimulationPhase phase, std::string name, SystemFn system)
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Systems cannot be registered while a tick is executing");
  if (lifecycle_ != Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.registration_closed",
                               "Systems must be registered before simulation initialization");
  if (name.empty() || !system)
    return core::Status::error(core::ErrorCategory::validation, "simulation.invalid_system",
                               "A system requires a non-empty name and callable");
  for (const auto& phase_systems : systems_)
  {
    for (const SystemEntry& entry : phase_systems)
      if (entry.name == name)
        return core::Status::error(core::ErrorCategory::validation, "simulation.duplicate_system",
                                   "A system with this name is already registered: " + name);
  }

  systems_[phase_index(phase)].push_back(SystemEntry{phase, std::move(name), std::move(system)});
  ++system_count_;
  return core::Status::ok();
}

std::size_t Simulation::registered_system_count() const noexcept
{
  return system_count_;
}

core::Status Simulation::add_rng_stream(std::string name, std::uint64_t seed)
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "RNG streams cannot be added while a tick is executing");
  if (lifecycle_ != Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.registration_closed",
                               "RNG streams must be registered before simulation initialization");
  return rng_.add_stream(std::move(name), seed);
}

core::Status Simulation::initialize(std::shared_ptr<const content::ResolvedContent> content,
                                    std::int64_t initial_counter)
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Simulation cannot be initialized during a tick");
  if (lifecycle_ == Lifecycle::stopped)
    return core::Status::error(core::ErrorCategory::refused, "simulation.stopped", "Simulation has been stopped");
  if (lifecycle_ != Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.already_initialized",
                               "Simulation is already initialized");
  if (content == nullptr)
    return core::Status::error(core::ErrorCategory::validation, "content.missing", "Resolved content must not be null");
  if (content->revision().empty())
    return core::Status::error(core::ErrorCategory::validation, "content.empty_revision",
                               "Resolved content revision must not be empty");

  content_ = std::move(content);
  state_ = SyntheticState(initial_counter);
  clock_.restore(0);
  trace_.clear();
  trace_dropped_ = 0;
  next_trace_sequence_ = 0;
  pending_handover_.reset();
  lifecycle_ = Lifecycle::running;
  return core::Status::ok();
}

core::Status Simulation::advance_tick()
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Simulation cannot advance reentrantly");
  if (lifecycle_ == Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.not_initialized",
                               "Simulation must be initialized before advancing time");
  if (lifecycle_ == Lifecycle::stopped)
    return core::Status::error(core::ErrorCategory::refused, "simulation.stopped",
                               "Stopped simulation cannot advance time");
  if (lifecycle_ == Lifecycle::paused)
    return core::Status::error(core::ErrorCategory::refused, "simulation.paused",
                               "Paused simulation cannot advance time");
  if (clock_.current_tick() == kMaxTick)
    return core::Status::error(core::ErrorCategory::resource_exhausted, "time.tick_overflow",
                               "Logical tick counter is exhausted");

  // Ordinary successful ticks perform no full-state snapshot or rollback copy.
  // Returned errors and thrown exceptions leave partial semantic mutations and
  // retained trace events in place; the clock advances only on success. The
  // guard always clears active execution state and any pending handover.
  executing_tick_ = true;
  const TickExecutionGuard guard(*this);
  const Tick tick_index = clock_.current_tick();
  append_trace_event(TraceEventKind::tick_started, std::nullopt, "tick", 0);

  constexpr SimulationPhase phases[] = {SimulationPhase::prepare, SimulationPhase::simulate, SimulationPhase::finalize};
  for (const SimulationPhase phase : phases)
  {
    append_trace_event(TraceEventKind::phase_started, phase, to_string(phase), 0);
    for (SystemEntry& entry : systems_[phase_index(phase)])
    {
      SimulationContext context(*this, tick_index, phase);
      const core::Status status = entry.system(context);
      if (!status)
        return status;
      append_trace_event(TraceEventKind::system_executed, phase, entry.name, 0);
    }
  }

  if (pending_handover_.has_value())
    return core::Status::error(core::ErrorCategory::validation, "state.handover_unconsumed",
                               "A staged handover was not consumed during the tick");

  append_trace_event(TraceEventKind::tick_completed, std::nullopt, "tick", 0);
  return clock_.advance();
}

void Simulation::record_trace_event(TraceEventKind kind, std::string_view label, std::int64_t value)
{
  append_trace_event(kind, std::nullopt, label, value);
}

core::Status Simulation::create_entity(EntityId& out)
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Entities cannot be created during a tick");
  if (lifecycle_ == Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.not_initialized",
                               "Simulation must be initialized before creating entities");
  if (lifecycle_ == Lifecycle::stopped)
    return core::Status::error(core::ErrorCategory::refused, "simulation.stopped",
                               "Stopped simulation cannot create entities");
  return entities_.create(out);
}

core::Status Simulation::destroy_entity(EntityId id)
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Entities cannot be destroyed during a tick");
  if (lifecycle_ == Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.not_initialized",
                               "Simulation must be initialized before destroying entities");
  if (lifecycle_ == Lifecycle::stopped)
    return core::Status::error(core::ErrorCategory::refused, "simulation.stopped",
                               "Stopped simulation cannot destroy entities");
  return entities_.destroy(id);
}

core::Status Simulation::set_entity_payload(EntityId id, EntityPayload payload)
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Entity payloads cannot be changed during a tick through this interface");
  if (lifecycle_ == Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.not_initialized",
                               "Simulation must be initialized before changing entity payloads");
  if (lifecycle_ == Lifecycle::stopped)
    return core::Status::error(core::ErrorCategory::refused, "simulation.stopped",
                               "Stopped simulation cannot change entity payloads");
  return entities_.set_payload(id, payload);
}

core::Status Simulation::pause()
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Simulation cannot pause during a tick");
  if (lifecycle_ == Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.not_initialized",
                               "Simulation must be initialized before pausing");
  if (lifecycle_ == Lifecycle::stopped)
    return core::Status::error(core::ErrorCategory::refused, "simulation.stopped", "Stopped simulation cannot pause");
  if (lifecycle_ == Lifecycle::paused)
    return core::Status::error(core::ErrorCategory::refused, "simulation.already_paused",
                               "Simulation is already paused");
  lifecycle_ = Lifecycle::paused;
  return core::Status::ok();
}

core::Status Simulation::resume()
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Simulation cannot resume during a tick");
  if (lifecycle_ == Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.not_initialized",
                               "Simulation must be initialized before resuming");
  if (lifecycle_ == Lifecycle::stopped)
    return core::Status::error(core::ErrorCategory::refused, "simulation.stopped", "Stopped simulation cannot resume");
  if (lifecycle_ != Lifecycle::paused)
    return core::Status::error(core::ErrorCategory::refused, "simulation.not_paused", "Simulation is not paused");
  lifecycle_ = Lifecycle::running;
  return core::Status::ok();
}

core::Status Simulation::shutdown()
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Simulation cannot shut down during a tick");
  if (lifecycle_ == Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.not_initialized",
                               "Simulation must be initialized before shutdown");
  if (lifecycle_ == Lifecycle::stopped)
    return core::Status::error(core::ErrorCategory::refused, "simulation.stopped", "Simulation is already stopped");
  pending_handover_.reset();
  lifecycle_ = Lifecycle::stopped;
  return core::Status::ok();
}

core::Status Simulation::configure_trace(TraceOptions options)
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Trace configuration cannot change during a tick");
  trace_options_ = options;
  trace_.clear();
  trace_dropped_ = 0;
  return core::Status::ok();
}

core::Status Simulation::clear_trace()
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Trace cannot be cleared during a tick");
  trace_.clear();
  trace_dropped_ = 0;
  return core::Status::ok();
}

const TraceOptions& Simulation::trace_options() const noexcept
{
  return trace_options_;
}

std::size_t Simulation::trace_dropped() const noexcept
{
  return trace_dropped_;
}

bool Simulation::is_initialized() const noexcept
{
  return lifecycle_ == Lifecycle::running || lifecycle_ == Lifecycle::paused;
}

bool Simulation::is_paused() const noexcept
{
  return lifecycle_ == Lifecycle::paused;
}

bool Simulation::is_stopped() const noexcept
{
  return lifecycle_ == Lifecycle::stopped;
}

bool Simulation::is_running() const noexcept
{
  return lifecycle_ == Lifecycle::running;
}

Tick Simulation::current_tick() const noexcept
{
  return clock_.current_tick();
}

const content::ResolvedContent* Simulation::resolved_content() const noexcept
{
  return content_.get();
}

const EntityStore& Simulation::entities() const noexcept
{
  return entities_;
}

const RngService& Simulation::rng() const noexcept
{
  return rng_;
}

const SyntheticState& Simulation::state() const noexcept
{
  return state_;
}

const std::vector<TraceEvent>& Simulation::trace() const noexcept
{
  return trace_;
}

std::string Simulation::trace_text() const
{
  return ct::sim::trace_text(trace_);
}

std::uint64_t Simulation::trace_fingerprint() const
{
  return ct::sim::trace_fingerprint(trace_);
}

std::uint64_t Simulation::state_fingerprint() const
{
  std::string canonical;
  canonical += "ct-state-v2\n";
  canonical += "content=";
  if (content_ != nullptr)
    append_canonical_text(canonical, content_->revision());
  canonical += '\n';
  canonical += "tick=";
  canonical += std::to_string(clock_.current_tick());
  canonical += '\n';
  canonical += "mode=";
  canonical +=
    lifecycle_name(lifecycle_ == Lifecycle::created, lifecycle_ == Lifecycle::stopped, lifecycle_ == Lifecycle::paused);
  canonical += '\n';

  const std::vector<RngStreamSnapshot> rng_snapshot = rng_.capture();
  canonical += "rng_count=";
  canonical += std::to_string(rng_snapshot.size());
  canonical += '\n';
  for (const RngStreamSnapshot& entry : rng_snapshot)
  {
    canonical += "rng name=";
    append_canonical_text(canonical, entry.name);
    canonical += " seed=";
    canonical += hex_u64(entry.seed);
    canonical += " state=";
    canonical += hex_u64(entry.state);
    canonical += '\n';
  }

  const EntityStoreSnapshot entity_snapshot = entities_.capture();
  canonical += "entity_record_version=";
  canonical += std::to_string(entity_snapshot.version);
  canonical += '\n';
  canonical += "entity_count=";
  canonical += std::to_string(entity_snapshot.records.size());
  canonical += '\n';
  for (const EntitySnapshotRecord& record : entity_snapshot.records)
  {
    canonical += "entity payload=";
    if (record.payload.has_value())
    {
      canonical += "tag:";
      canonical += hex_u64(record.payload->tag);
      canonical += ":value:";
      canonical += std::to_string(record.payload->value);
    }
    else
    {
      canonical += "none";
    }
    canonical += '\n';
  }

  const SyntheticStateSnapshot state_snapshot = state_.capture();
  canonical += "state counter=";
  canonical += std::to_string(state_snapshot.counter);
  canonical += " updates=";
  canonical += std::to_string(state_snapshot.updates);
  canonical += '\n';
  return fnv1a64(canonical);
}

core::Status Simulation::snapshot(SimulationSnapshot& out) const
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Simulation cannot be snapshotted during a tick");
  if (lifecycle_ == Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.not_initialized",
                               "Simulation must be initialized before snapshot");
  if (lifecycle_ == Lifecycle::stopped)
    return core::Status::error(core::ErrorCategory::refused, "simulation.stopped",
                               "Stopped simulation cannot be snapshotted");

  SimulationSnapshot result;
  result.content_revision = content_->revision();
  result.completed_ticks = clock_.current_tick();
  result.paused = lifecycle_ == Lifecycle::paused;
  result.entities = entities_.capture();
  result.rng_streams = rng_.capture();
  result.state = state_.capture();
  result.next_trace_sequence = next_trace_sequence_;
  out = std::move(result);
  return core::Status::ok();
}

core::Status Simulation::restore(const SimulationSnapshot& snapshot)
{
  if (executing_tick_)
    return core::Status::error(core::ErrorCategory::refused, "simulation.reentrant",
                               "Simulation cannot restore a snapshot during a tick");
  if (lifecycle_ == Lifecycle::created)
    return core::Status::error(core::ErrorCategory::refused, "simulation.not_initialized",
                               "Simulation must be initialized before snapshot restore");
  if (lifecycle_ == Lifecycle::stopped)
    return core::Status::error(core::ErrorCategory::refused, "simulation.stopped",
                               "Stopped simulation cannot restore a snapshot");
  if (content_ == nullptr || snapshot.content_revision != content_->revision())
    return core::Status::error(core::ErrorCategory::validation, "snapshot.content_mismatch",
                               "Snapshot content revision does not match this simulation");

  const core::Status rng_validation = rng_.validate_snapshot(snapshot.rng_streams);
  if (!rng_validation)
    return rng_validation;
  const core::Status entity_validation = entities_.validate_snapshot(snapshot.entities);
  if (!entity_validation)
    return entity_validation;

  // Validation completed before mutation. A successful entity restore advances
  // the entity-store restoration epoch, invalidating all earlier handles. An
  // allocation failure while mutating propagates and leaves fail-stop partial
  // state for the caller to discard; no rollback failure is swallowed.
  const core::Status entity_restore = entities_.restore(snapshot.entities);
  if (!entity_restore)
    return entity_restore;
  const core::Status rng_restore = rng_.restore(snapshot.rng_streams);
  if (!rng_restore)
    return rng_restore;

  clock_.restore(snapshot.completed_ticks);
  state_.restore(snapshot.state);
  lifecycle_ = snapshot.paused ? Lifecycle::paused : Lifecycle::running;
  pending_handover_.reset();
  trace_.clear();
  trace_dropped_ = 0;
  next_trace_sequence_ = snapshot.next_trace_sequence;
  return core::Status::ok();
}

} // namespace ct::sim
