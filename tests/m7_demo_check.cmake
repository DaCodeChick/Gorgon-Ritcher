if(NOT DEFINED CT_HEADLESS)
  message(FATAL_ERROR "CT_HEADLESS must name the gorgon-ritcher-headless executable")
endif()
if(NOT DEFINED CT_CAMPAIGN_ROOT)
  message(FATAL_ERROR "CT_CAMPAIGN_ROOT must name the presentation slice campaign directory")
endif()

set(full_caps
  core.color@1 core.layers@1 core.text@1 core.ui@1 core.audio_cue@1
  standard.true_color@1 standard.utf8_text@1 standard.proportional_text@1 standard.clip_region@1
  standard.camera@1 standard.transitions@1 standard.sequence_audio@1
  modern.high_resolution@2 modern.widescreen@1 modern.additional_layers@1 modern.parallax@1
  modern.palette_animation@1 modern.particles@1 modern.dynamic_lighting@1 modern.programmable_effects@1
  modern.multi_locale@1 modern.high_gain_mixing@1 studio.parallax_boost@1
)
set(fallback_caps
  core.color@1 core.layers@1 core.text@1 core.ui@1 core.audio_cue@1
  standard.true_color@1 standard.utf8_text@1 standard.proportional_text@1 standard.clip_region@1
  standard.camera@1 standard.transitions@1 standard.sequence_audio@1
  modern.high_resolution@2 modern.widescreen@1 modern.additional_layers@1 modern.parallax@1
  modern.palette_animation@1 modern.programmable_effects@1 modern.multi_locale@1
  modern.high_gain_mixing@1 studio.parallax_boost@1
)
set(minimal_caps core.color@1 core.layers@1 core.text@1 core.ui@1 core.audio_cue@1)
set(version_caps ${full_caps})
list(REMOVE_ITEM version_caps modern.high_resolution@2)
list(APPEND version_caps modern.high_resolution@1)

function(run_demo out_var root caps_var locale grant_ops)
  set(args
    --campaign-root "${root}"
    --campaign-id "presentation.slice:campaign.definition/night_show"
    --seed 42
    --presentation-locale "${locale}"
  )
  foreach(capability IN LISTS ${caps_var})
    list(APPEND args --presentation-capability "${capability}")
  endforeach()
  if(NOT grant_ops STREQUAL "")
    list(APPEND args --grant "presentation.slice:script.definition/presenter=${grant_ops}")
  endif()
  list(APPEND args
    --event present_scene
    --input begin_show
    --field-move east --field-move east --field-move east --field-move east
    --field-handover camp 1 1
    --input finish_show
    --dump-presentation
  )
  execute_process(COMMAND "${CT_HEADLESS}" ${args}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "M7 presentation headless run failed (${result}): ${error}")
  endif()
  if(NOT error STREQUAL "")
    message(FATAL_ERROR "M7 presentation headless run wrote unexpected standard error: ${error}")
  endif()
  set(${out_var} "${output}" PARENT_SCOPE)
endfunction()

function(expect_failure out_var root caps_var locale expected_error)
  set(args
    --campaign-root "${root}"
    --campaign-id "presentation.slice:campaign.definition/night_show"
    --seed 42
    --presentation-locale "${locale}"
  )
  foreach(capability IN LISTS ${caps_var})
    list(APPEND args --presentation-capability "${capability}")
  endforeach()
  execute_process(COMMAND "${CT_HEADLESS}" ${args}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
  if(result EQUAL 0)
    message(FATAL_ERROR "M7 presentation headless run unexpectedly succeeded")
  endif()
  string(FIND "${error}" "${expected_error}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "M7 presentation refusal did not report '${expected_error}': ${error}")
  endif()
  set(${out_var} "${output}${error}" PARENT_SCOPE)
endfunction()

function(require_text text needle)
  string(FIND "${text}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "M7 presentation headless output is missing '${needle}':\n${text}")
  endif()
endfunction()

function(extract_pattern text pattern out_var)
  string(REGEX MATCH "${pattern}" match "${text}")
  if(match STREQUAL "")
    message(FATAL_ERROR "M7 presentation output does not match '${pattern}'")
  endif()
  set(${out_var} "${CMAKE_MATCH_1}" PARENT_SCOPE)
endfunction()

run_demo(first "${CT_CAMPAIGN_ROOT}" full_caps en "presentation.emit,time.read")
run_demo(second "${CT_CAMPAIGN_ROOT}" full_caps en "presentation.emit,time.read")
if(NOT first STREQUAL second)
  message(FATAL_ERROR "M7 presentation headless output differs between identical runs")
endif()
string(SHA256 digest "${first}")
if(NOT digest STREQUAL "9f5e1e548ba4ed76549d8e40ecc16d7b72e88fb59ddcc1dd0ff61cd14a6d2376")
  message(FATAL_ERROR "M7 presentation reference output SHA-256 mismatch: ${digest}")
endif()
foreach(needle
    "presentation_negotiation provider=headless_custom accepted=1 locale=en requirements=30 fallbacks=0 fingerprint=4CBC235BCCD367FF"
    "presentation_frame tick=7 logical_tick=7 scene=presentation.slice:presentation.scene/parallax_stage scene_key=camp epoch=3 items=16 texts=3 focus=help music=presentation.slice:presentation.audio/theme sfx=presentation.slice:presentation.audio/chime signals=0 frame_fingerprint="
    "presentation_text key=guide_line family=dialogue locale=en fallback=0 font_fallback=0 lines=1 value=\"Welcome, traveler.\""
    "presentation_text key=help_line family=help locale=en fallback=0 font_fallback=0 lines=2 value=\"Use left and right to browse.\""
    "presentation_text key=show_title family=menu locale=en fallback=0 font_fallback=0 lines=1 value=\"Starlight Stage\""
    "presentation_audio_cue tick=0 action=play_music audio=presentation.slice:presentation.audio/theme gain=220 applied=1"
    "presentation_audio_cue tick=4 action=play_sfx audio=presentation.slice:presentation.audio/chime gain=240 applied=1"
    "presentation_audio_cue tick=20 action=stop_sfx audio= gain=0 applied=0"
    "presentation_retirements count=2 fingerprint=8A44B0D46A052B38"
    "item kind=scene_layer order=10 source=far_hills resource=presentation.slice:presentation.visual/hills pos=-80,-5 size=640x140 opacity=240 parallax=50 blend=alpha effect=palette_cycle p1=1 p2=2"
    "ui layout=presentation.slice:presentation.ui/stage_ui focus=help selected=help focusable=menu,help"
    "signal ui.flash"
    "signal focus.help"
    "event_context id=1 state=completed trigger=present_scene event=presentation.slice:event.definition/present_scene script=presentation.slice:script.definition/presenter actor_scope=0 capabilities=513"
    "outcome=presentation.slice:campaign.outcome/curtain"
)
  require_text("${first}" "${needle}")
endforeach()
extract_pattern("${first}" "frame_fingerprint=([0-9A-F]+)" full_frame_fingerprint)
extract_pattern("${first}" "presentation_provider frames=8 digest=([0-9A-F]+)" full_provider_digest)

run_demo(fallback "${CT_CAMPAIGN_ROOT}" fallback_caps en "presentation.emit,time.read")
require_text("${fallback}" "presentation_negotiation provider=headless_custom accepted=1 locale=en requirements=30 fallbacks=4")
require_text("${fallback}" "capability=modern.particles min=1 status=fallback resolved=standard.true_color")
require_text("${fallback}" "capability=modern.dynamic_lighting min=1 status=fallback resolved=modern.palette_animation")
require_text("${fallback}" "frame_fingerprint=${full_frame_fingerprint}")
require_text("${fallback}" "presentation_provider frames=8 digest=${full_provider_digest}")

expect_failure(refused_minimal "${CT_CAMPAIGN_ROOT}" minimal_caps en "presentation.capability_unsupported")
expect_failure(refused_version "${CT_CAMPAIGN_ROOT}" version_caps en "presentation.capability_version_unsupported")

run_demo(ungranted "${CT_CAMPAIGN_ROOT}" full_caps en "time.read")
require_text("${ungranted}" "event_context id=1 state=failed trigger=present_scene")
require_text("${ungranted}" "diagnostic_code=capability.denied")
require_text("${ungranted}" "focus=menu")
extract_pattern("${ungranted}" "frame_fingerprint=([0-9A-F]+)" ungranted_frame_fingerprint)
if(ungranted_frame_fingerprint STREQUAL full_frame_fingerprint)
  message(FATAL_ERROR "Ungranted script did not leave the initial presentation focus")
endif()
string(FIND "${ungranted}" "signal ui.flash" ungranted_signals)
if(NOT ungranted_signals EQUAL -1)
  message(FATAL_ERROR "Script without presentation.emit grant still emitted presentation signals")
endif()

run_demo(french "${CT_CAMPAIGN_ROOT}" full_caps fr "presentation.emit,time.read")
require_text("${french}" "presentation_text key=show_title family=menu locale=fr fallback=0 font_fallback=1 lines=1 value=\"Scène Étoilée\"")
require_text("${french}" "presentation_text key=guide_line family=dialogue locale=fr fallback=0 font_fallback=0 lines=1 value=\"Bienvenue, voyageur.\"")

run_demo(german "${CT_CAMPAIGN_ROOT}" full_caps de "presentation.emit,time.read")
require_text("${german}" "presentation_text key=show_title family=menu locale=en fallback=1 font_fallback=0 lines=1 value=\"Starlight Stage\"")
require_text("${german}" "presentation_text key=guide_line family=dialogue locale=en fallback=1 font_fallback=0 lines=1 value=\"Welcome, traveler.\"")

set(edit_root "${CMAKE_CURRENT_BINARY_DIR}/ct_m7_edited_campaign")
file(REMOVE_RECURSE "${edit_root}")
file(MAKE_DIRECTORY "${edit_root}")
file(COPY "${CT_CAMPAIGN_ROOT}/" DESTINATION "${edit_root}")
file(READ "${edit_root}/presentation_slice.ctpkg" package_text)
string(REPLACE "default_text \"Starlight Stage\"" "default_text \"Midnight Stage\"" package_text "${package_text}")
string(REPLACE "entry 0 play_music presentation.slice:presentation.audio/theme 220 0 true"
  "entry 0 play_music presentation.slice:presentation.audio/theme 140 0 true" package_text "${package_text}")
file(WRITE "${edit_root}/presentation_slice.ctpkg" "${package_text}")
run_demo(edited "${edit_root}" full_caps en "presentation.emit,time.read")
require_text("${edited}" "presentation_text key=show_title family=menu locale=en fallback=0 font_fallback=0 lines=1 value=\"Midnight Stage\"")
require_text("${edited}" "presentation_audio_cue tick=0 action=play_music audio=presentation.slice:presentation.audio/theme gain=140 applied=1")
require_text("${edited}" "outcome=presentation.slice:campaign.outcome/curtain")
extract_pattern("${edited}" "frame_fingerprint=([0-9A-F]+)" edited_frame_fingerprint)
if(edited_frame_fingerprint STREQUAL full_frame_fingerprint)
  message(FATAL_ERROR "Authored presentation edit did not change the logical frame fingerprint")
endif()
file(REMOVE_RECURSE "${edit_root}")

message(STATUS "M7 presentation headless reproducibility check passed")
