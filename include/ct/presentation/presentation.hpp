#pragma once

#include <ct/content/presentation_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>
#include <ct/presentation/capability.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Backend-neutral logical presentation, text, UI and audio services.
///
/// Logical presentation consumes explicit semantic observations and explicit logical
/// presentation time. It never mutates authoritative simulation state, never consumes
/// gameplay RNG and never exposes backend handles to content or simulation. Coordinates
/// are logical presentation units and are independent of traversal cell geometry.
namespace ct::presentation
{

/// @brief Logical two-dimensional position in presentation units.
struct LogicalPosition final
{
  /// Logical horizontal coordinate.
  std::int32_t x{0};
  /// Logical vertical coordinate.
  std::int32_t y{0};

  friend bool operator==(const LogicalPosition&, const LogicalPosition&) = default;
};

/// @brief Logical rectangle in presentation units.
struct LogicalRect final
{
  /// Logical horizontal origin.
  std::int32_t x{0};
  /// Logical vertical origin.
  std::int32_t y{0};
  /// Positive logical width.
  std::int32_t width{0};
  /// Positive logical height.
  std::int32_t height{0};

  friend bool operator==(const LogicalRect&, const LogicalRect&) = default;
};

/// @brief Semantic observation of one presentable entity.
///
/// Entity records are supplied by the caller from authoritative state. Positions are
/// logical presentation units, not traversal cells. `state` carries semantic tokens such
/// as facing or solidity for presentation binding only.
struct PresentationEntityObservation final
{
  /// Local semantic name such as `leader`, an actor name or an object name.
  std::string id{};
  /// Semantic entity kind token such as `leader`, `actor` or `object`.
  std::string kind{};
  /// Logical presentation position.
  LogicalPosition position{};
  /// Semantic state token; may be empty.
  std::string state{};
  /// Whether the entity is visible to presentation.
  bool visible{true};

  friend bool operator==(const PresentationEntityObservation&, const PresentationEntityObservation&) = default;
};

/// @brief Explicit semantic observation consumed by presentation evaluation.
///
/// This value is caller-owned input. It carries no mutable handles and grants no write
/// access to campaign, field or simulation state. `scene_key` identifies the logical
/// place or scene instance; a change retires the prior presentation scene.
struct PresentationObservation final
{
  /// Authoritative logical tick at observation time.
  std::uint64_t logical_tick{0};
  /// Logical place or scene key; empty selects the default presentation scene.
  std::string scene_key{};
  /// Current campaign stage identity canonical text; may be empty.
  std::string stage{};
  /// Current terminal outcome canonical text; empty when no outcome was reached.
  std::string outcome{};
  /// Whether an outcome was reached successfully.
  bool outcome_success{false};
  /// Current interaction descriptor; may be empty.
  std::string interaction{};
  /// Requested focused UI element name; empty keeps layout initial focus.
  std::string focused_element{};
  /// Presentable entity observations in canonical order.
  std::vector<PresentationEntityObservation> entities{};
  /// Bounded script-originated presentation signal tokens in emission order.
  std::vector<std::string> signals{};

  friend bool operator==(const PresentationObservation&, const PresentationObservation&) = default;
};

/// @brief Bounded resource limits for presentation evaluation.
struct PresentationLimits final
{
  /// Maximum display-list items produced by one evaluation.
  std::size_t max_display_items{512};
  /// Maximum resolved text bytes produced by one evaluation.
  std::size_t max_text_bytes{65536};
  /// Maximum timeline events produced by one evaluation.
  std::size_t max_timeline_events{512};
  /// Maximum observation entities accepted by one evaluation.
  std::size_t max_observation_entities{256};
  /// Maximum script signals accepted by one evaluation.
  std::size_t max_signals{64};
  /// Maximum fallback chain depth when resolving fonts.
  std::size_t max_font_fallback_depth{8};
};

/// @brief Logical display-list item kind.
enum class DisplayItemKind : std::uint8_t
{
  /// Scene layer bound to a visual or animation resource.
  scene_layer,
  /// Observation entity without a matching authored layer.
  observation_entity,
  /// Resolved localized text display item.
  text,
  /// Logical UI element.
  ui_element,
};

/// @brief Returns the canonical lowercase display item kind token.
[[nodiscard]] const char* to_string(DisplayItemKind kind) noexcept;

/// @brief One deterministic display-list entry.
///
/// Items are sorted by `order`, kind, source name, resource and state. Resource strings
/// are canonical content identities, never backend handles.
struct DisplayItem final
{
  /// Item kind.
  DisplayItemKind kind{DisplayItemKind::scene_layer};
  /// Ordering key; lower values appear earlier.
  std::int32_t order{0};
  /// Local source name (layer, entity, text key or element name).
  std::string source{};
  /// Canonical resource identity; empty for unbound observation entities.
  std::string resource{};
  /// Logical position.
  LogicalPosition position{};
  /// Logical width in presentation units.
  std::int32_t width{0};
  /// Logical height in presentation units.
  std::int32_t height{0};
  /// Opacity in 0..255.
  std::int32_t opacity{255};
  /// Parallax percent applied against the logical camera; 100 means no parallax.
  std::int32_t parallax{100};
  /// Presentation blend mode token.
  std::string blend{};
  /// Logical effect token; empty for none.
  std::string effect{};
  /// First explicit effect parameter.
  std::int32_t effect_param1{0};
  /// Second explicit effect parameter.
  std::int32_t effect_param2{0};
  /// Whether an explicit clip rectangle applies.
  bool clipped{false};
  /// Clip rectangle when `clipped` is true.
  LogicalRect clip{};
  /// Logical visibility.
  bool visible{true};
  /// Whether this item can receive logical focus.
  bool focusable{false};
  /// Whether this item currently has logical focus.
  bool focused{false};
  /// Optional semantic interaction boundary token; empty when presentation-only.
  std::string action{};
  /// Semantic state token such as facing, solidity or focus state.
  std::string state{};
  /// Canonical animation identity when driven by an animation resource.
  std::string animation{};
  /// Active animation frame index.
  std::uint32_t animation_frame{0};

  friend bool operator==(const DisplayItem&, const DisplayItem&) = default;
};

/// @brief One resolved localized text with logical layout.
struct ResolvedText final
{
  /// Text definition identity.
  content::ContentId id{};
  /// Stable message key.
  std::string key{};
  /// Distinct execution family token.
  std::string family{};
  /// Effective locale token after any fallback.
  std::string locale{};
  /// Whether a declared fallback locale was used.
  bool fallback_used{false};
  /// Resolved UTF-8 text.
  std::string text{};
  /// Logical wrapped lines in logical columns.
  std::vector<std::string> lines{};
  /// Font definition identity used for glyph coverage; empty when unstyled.
  content::ContentId font{};
  /// Whether font fallback was used.
  bool font_fallback_used{false};
  /// Number of decoded Unicode code points laid out.
  std::uint32_t code_points{0};

  friend bool operator==(const ResolvedText&, const ResolvedText&) = default;
};

/// @brief Logical UI focus and selection state.
struct PresentationUiState final
{
  /// UI layout identity canonical text.
  std::string layout{};
  /// Focused element local name; empty when no element has focus.
  std::string focus{};
  /// Focusable element names in canonical order.
  std::vector<std::string> focusable{};
  /// Selected element local name; empty when none.
  std::string selected{};

  friend bool operator==(const PresentationUiState&, const PresentationUiState&) = default;
};

/// @brief One deterministic logical audio timeline entry.
struct AudioTimelineEvent final
{
  /// Logical tick at which the cue occurs.
  std::uint64_t tick{0};
  /// Cue action token.
  std::string action{};
  /// Canonical audio resource identity; empty when the action has no resource.
  std::string audio{};
  /// Logical gain in 0..255.
  std::int32_t gain{255};
  /// Non-negative duration in ticks.
  std::int32_t duration_ticks{0};
  /// Whether playback loops where applicable.
  bool loop{false};
  /// True when the cue tick is at or before the evaluation tick.
  bool applied{false};

  friend bool operator==(const AudioTimelineEvent&, const AudioTimelineEvent&) = default;
};

/// @brief Logical audio playback state computed from the cue timeline.
struct PresentationAudioState final
{
  /// Active music resource identity; empty when none.
  std::string active_music{};
  /// Active music gain in 0..255.
  std::int32_t music_gain{255};
  /// Active music loop flag.
  bool music_loop{false};
  /// Active sound-effect resource identity; empty when none.
  std::string active_sfx{};
  /// Active sound-effect gain in 0..255.
  std::int32_t sfx_gain{255};
  /// Whether the active sound effect loops.
  bool sfx_loop{false};

  friend bool operator==(const PresentationAudioState&, const PresentationAudioState&) = default;
};

/// @brief Logical scene transition state at evaluation time.
struct PresentationTransitionState final
{
  /// Transition kind token.
  std::string kind{"cut"};
  /// Declared duration in ticks.
  std::int32_t ticks{0};
  /// Elapsed ticks since scene entry, clamped to `ticks`.
  std::int32_t elapsed_ticks{0};
  /// Progress in permille (0..1000).
  std::int32_t progress_permille{1000};

  friend bool operator==(const PresentationTransitionState&, const PresentationTransitionState&) = default;
};

/// @brief Deterministic backend-neutral presentation frame.
///
/// A frame is an immutable value produced from explicit logical time and observation. It
/// contains no backend handles and grants no gameplay authority.
struct PresentationFrame final
{
  /// Logical presentation tick used for animation, transition and cue evaluation.
  std::uint64_t presentation_tick{0};
  /// Authoritative logical tick copied from the observation.
  std::uint64_t logical_tick{0};
  /// Show definition identity canonical text.
  std::string show{};
  /// Scene definition identity canonical text.
  std::string scene{};
  /// Logical place or scene key from the observation.
  std::string scene_key{};
  /// Monotonic scene instance epoch within the session.
  std::uint64_t scene_epoch{1};
  /// Transition state.
  PresentationTransitionState transition{};
  /// Canonical logical backdrop color.
  std::string backdrop_color{};
  /// Display-list items in canonical order.
  std::vector<DisplayItem> display_list{};
  /// Resolved texts in canonical definition identity order.
  std::vector<ResolvedText> texts{};
  /// Logical UI state.
  PresentationUiState ui{};
  /// Ordered logical audio timeline.
  std::vector<AudioTimelineEvent> timeline{};
  /// Applied logical audio playback state.
  PresentationAudioState audio{};
  /// Script-originated signals copied from the observation in emission order.
  std::vector<std::string> signals{};

  friend bool operator==(const PresentationFrame&, const PresentationFrame&) = default;
};

/// @brief Replaceable logical presentation-provider boundary.
///
/// Providers declare supported capabilities and receive immutable logical frames. They
/// have no access to simulation, campaign or scripting state and cannot alter semantic
/// outcomes. All methods execute on the engine thread; callers must keep the provider
/// alive for the presentation session lifetime.
class PresentationProvider
{
public:
  PresentationProvider() = default;
  PresentationProvider(const PresentationProvider&) = delete;
  PresentationProvider& operator=(const PresentationProvider&) = delete;
  PresentationProvider(PresentationProvider&&) = delete;
  PresentationProvider& operator=(PresentationProvider&&) = delete;
  /// @brief Destroys the provider.
  virtual ~PresentationProvider() = default;

  /// @brief Returns a stable provider name.
  [[nodiscard]] virtual std::string_view name() const noexcept = 0;
  /// @brief Returns the provider's capability declaration.
  [[nodiscard]] virtual const ProviderDeclaration& declaration() const noexcept = 0;
  /// @brief Accepts one immutable logical frame.
  /// @return Status::ok() or a structured provider refusal/limit error.
  [[nodiscard]] virtual core::Status present(const PresentationFrame& frame) = 0;
  /// @brief Retires one scene instance before a later epoch may be presented.
  /// @param scene Scene definition identity.
  /// @param retired_epoch Scene epoch that is no longer valid.
  /// @return Status::ok() or a structured error.
  [[nodiscard]] virtual core::Status retire_scene(const content::ContentId& scene, std::uint64_t retired_epoch) = 0;
};

/// @brief Deterministic headless provider that records logical frames.
///
/// The provider owns only bounded copies of logical frames and retirement records. It
/// renders no pixels and plays no audio. Presenting a frame whose scene and epoch were
/// retired is refused as stale. Frame recording is bounded by `max_frames`.
class HeadlessRecordingProvider final : public PresentationProvider
{
public:
  /// @brief Constructs a headless provider from a declaration and frame bound.
  /// @param declaration Provider declaration; normalized copy retained.
  /// @param max_frames Maximum retained frames; zero refuses all presentations.
  HeadlessRecordingProvider(ProviderDeclaration declaration, std::size_t max_frames = 1024);

  /// @brief Returns the retained provider name.
  [[nodiscard]] std::string_view name() const noexcept override;
  /// @brief Returns the normalized capability declaration.
  [[nodiscard]] const ProviderDeclaration& declaration() const noexcept override;
  /// @brief Validates and records one logical frame.
  /// @return Status::ok(); refused/`presentation.stale_scene` when the frame's scene and
  /// epoch were retired; resource_exhausted/`presentation.limit_exceeded` when the frame
  /// bound is reached; provider status otherwise.
  [[nodiscard]] core::Status present(const PresentationFrame& frame) override;
  /// @brief Records a retired scene instance.
  /// @return Status::ok() unless a higher epoch was already retired for the scene.
  [[nodiscard]] core::Status retire_scene(const content::ContentId& scene, std::uint64_t retired_epoch) override;

  /// @brief Returns the retained frames in presentation order.
  [[nodiscard]] const std::vector<PresentationFrame>& frames() const noexcept;
  /// @brief Returns retired scene records in retirement order.
  [[nodiscard]] const std::vector<std::pair<content::ContentId, std::uint64_t>>& retired_scenes() const noexcept;
  /// @brief Clears retained frames, retirement records and the digest chain.
  void clear() noexcept;
  /// @brief Returns a chained FNV-1a 64-bit digest of presented canonical frames.
  [[nodiscard]] std::uint64_t digest() const noexcept;
  /// @brief Returns the declared frame bound.
  [[nodiscard]] std::size_t max_frames() const noexcept;

private:
  ProviderDeclaration declaration_{};
  std::size_t max_frames_{1024};
  std::vector<PresentationFrame> frames_{};
  std::vector<std::pair<content::ContentId, std::uint64_t>> retired_scenes_{};
  std::uint64_t digest_{0xcbf29ce484222325ULL};
};

/// @brief Options for creating a presentation session.
struct PresentationOptions final
{
  /// Requested locale token; empty selects the show default locale.
  std::string locale{};
  /// Bounded evaluation limits.
  PresentationLimits limits{};
};

/// @brief Recorded scene retirement or handover event.
struct SceneRetirement final
{
  /// Logical scene key that was retired.
  std::string scene_key{};
  /// Retired scene definition identity.
  content::ContentId scene{};
  /// Retired scene instance epoch.
  std::uint64_t epoch{0};
  /// Presentation tick of retirement.
  std::uint64_t tick{0};

  friend bool operator==(const SceneRetirement&, const SceneRetirement&) = default;
};

/// @brief Owns negotiated presentation plan and evaluates logical frames.
///
/// A session retains immutable resolved content, negotiated capability results and
/// references to its provider without assuming any backend. Independent sessions have
/// independent scene epochs, retirement histories and frame state. The session is
/// single-threaded, non-copyable and non-movable. Destruction calls no provider method;
/// callers retire a session explicitly when retirement semantics are required.
class PresentationSession final
{
public:
  PresentationSession(const PresentationSession&) = delete;
  PresentationSession& operator=(const PresentationSession&) = delete;
  PresentationSession(PresentationSession&&) = delete;
  PresentationSession& operator=(PresentationSession&&) = delete;
  /// @brief Destroys the session.
  ~PresentationSession();

  /// @brief Validates content, negotiates capabilities and creates a session.
  ///
  /// Validates the show and every reachable presentation definition, collects all
  /// declared capability requirements, validates and normalizes the provider declaration,
  /// negotiates deterministic capability results and refuses unsupported required
  /// capabilities before publishing a session. No simulation state is accessed.
  ///
  /// @param resolved_content Immutable resolved content retained by shared ownership.
  /// @param show_id Identity of an active `presentation.show` definition.
  /// @param provider Replaceable provider; must remain alive during session use.
  /// @param options Locale and bounded evaluation limits.
  /// @param out Receives the session only on success; unchanged on error.
  /// @return Status::ok(); validation statuses for missing/malformed content, or
  /// unsupported/`presentation.capability_unsupported` /
  /// `presentation.capability_version_unsupported` when a required capability is refused.
  [[nodiscard]] static core::Status create(std::shared_ptr<const content::ResolvedContent> resolved_content,
                                           const content::ContentId& show_id, PresentationProvider& provider,
                                           PresentationOptions options, std::unique_ptr<PresentationSession>& out);

  /// @brief Returns the show definition identity.
  [[nodiscard]] const content::ContentId& show_id() const noexcept;
  /// @brief Returns the effective requested locale token.
  [[nodiscard]] const std::string& locale() const noexcept;
  /// @brief Returns the canonical presentation frame count accepted by the session.
  [[nodiscard]] std::uint64_t evaluation_count() const noexcept;
  /// @brief Returns the deterministic capability negotiation result.
  [[nodiscard]] const NegotiationResult& negotiation() const noexcept;
  /// @brief Returns the provider name used by the session.
  [[nodiscard]] std::string_view provider_name() const noexcept;

  /// @brief Evaluates one logical frame at explicit logical presentation time.
  ///
  /// Evaluates scene layers, animation progression, camera, parallax, clipping, effects,
  /// localized text, font/glyph fallback, UI state, audio cues and scene transitions.
  /// A change of `observation.scene_key` retires the prior scene instance through the
  /// provider before presenting a new epoch. The immutable frame is submitted to the
  /// provider; provider failure propagates without retrying or degrading. Caller state
  /// is never mutated.
  ///
  /// @param observation Semantic observation copied from authoritative state.
  /// @param presentation_tick Explicit logical presentation time; must be non-negative.
  /// @param out Receives the frame only on success; unchanged on error.
  /// @return Status::ok(); refused/`presentation.session_retired`,
  /// `presentation.stale_scene`, validation statuses for unresolved locales, glyphs or
  /// text layout, resource_exhausted/`presentation.limit_exceeded` for bounded limits, or
  /// a provider status.
  [[nodiscard]] core::Status evaluate(const PresentationObservation& observation, std::uint64_t presentation_tick,
                                      PresentationFrame& out);

  /// @brief Retires the active scene and session; later evaluations are refused.
  /// @return Status::ok(), or the provider retirement status.
  [[nodiscard]] core::Status retire();

  /// @brief Reports whether `retire()` was called.
  [[nodiscard]] bool retired() const noexcept;
  /// @brief Returns recorded scene retirements and handovers in order.
  [[nodiscard]] const std::vector<SceneRetirement>& scene_history() const noexcept;
  /// @brief Returns negotiated fallback entries in canonical requirement order.
  [[nodiscard]] std::vector<NegotiationEntry> fallback_entries() const;

private:
  struct Plan;

  PresentationSession(std::shared_ptr<const content::ResolvedContent> resolved_content,
                      const content::ContentId& show_id, PresentationProvider* provider, PresentationOptions options,
                      NegotiationResult negotiation);
  [[nodiscard]] core::Status evaluate_texts(const PresentationObservation& observation, PresentationFrame& frame) const;
  [[nodiscard]] core::Status evaluate_scene(const PresentationObservation& observation, std::uint64_t presentation_tick,
                                            std::uint64_t scene_enter_tick, PresentationFrame& frame) const;
  [[nodiscard]] core::Status evaluate_audio(const PresentationObservation& observation, std::uint64_t presentation_tick,
                                            PresentationFrame& frame) const;

  std::shared_ptr<const content::ResolvedContent> content_{};
  content::ContentId show_id_{};
  PresentationProvider* provider_{nullptr};
  std::string provider_name_{};
  PresentationOptions options_{};
  NegotiationResult negotiation_{};
  std::unique_ptr<Plan> plan_{};
  bool retired_{false};
  bool has_active_scene_{false};
  std::string active_scene_key_{};
  content::ContentId active_scene_{};
  std::uint64_t scene_epoch_{0};
  std::uint64_t scene_enter_tick_{0};
  std::uint64_t last_tick_{0};
  std::uint64_t evaluation_count_{0};
  std::vector<SceneRetirement> scene_history_{};
};

/// @brief Returns canonical deterministic text for one presentation frame.
[[nodiscard]] std::string frame_text(const PresentationFrame& frame);

/// @brief Returns the FNV-1a 64-bit fingerprint of `frame_text(frame)`.
[[nodiscard]] std::uint64_t frame_fingerprint(const PresentationFrame& frame);

/// @brief Returns canonical text for a scene retirement record.
[[nodiscard]] std::string retirement_text(const std::vector<SceneRetirement>& history);

/// @brief Returns the FNV-1a 64-bit fingerprint of `retirement_text(history)`.
[[nodiscard]] std::uint64_t retirement_fingerprint(const std::vector<SceneRetirement>& history);

} // namespace ct::presentation
