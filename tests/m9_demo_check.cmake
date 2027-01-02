if(NOT DEFINED CT_PERSISTENCE)
  message(FATAL_ERROR "CT_PERSISTENCE must name the gorgon-ritcher-persistence executable")
endif()
if(NOT DEFINED CT_SOURCE_DIR)
  message(FATAL_ERROR "CT_SOURCE_DIR must name the source directory")
endif()
if(NOT DEFINED CT_CHECK_DIR)
  message(FATAL_ERROR "CT_CHECK_DIR must name an isolated check directory")
endif()

file(REMOVE_RECURSE "${CT_CHECK_DIR}")
file(MAKE_DIRECTORY "${CT_CHECK_DIR}")

function(run_tool out_var expected_result)
  execute_process(COMMAND "${CT_PERSISTENCE}" ${ARGN}
    WORKING_DIRECTORY "${CT_SOURCE_DIR}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
  if(NOT result EQUAL expected_result)
    message(FATAL_ERROR "M9 persistence command failed (${result}, expected ${expected_result}): ${ARGN}\n${error}\n${output}")
  endif()
  if(expected_result EQUAL 0 AND NOT error STREQUAL "")
    message(FATAL_ERROR "M9 persistence command wrote unexpected standard error: ${error}\n${ARGN}")
  endif()
  set(${out_var} "${output}" PARENT_SCOPE)
  set(${out_var}_ERROR "${error}" PARENT_SCOPE)
endfunction()

function(check_output_hash label text expected_sha)
  string(SHA256 digest "${text}")
  if(NOT digest STREQUAL expected_sha)
    message(FATAL_ERROR "M9 reference ${label} SHA-256 mismatch: ${digest} (expected ${expected_sha})")
  endif()
endfunction()

set(create_migration_args
  --command create
  --campaign-root "${CT_SOURCE_DIR}/campaigns/persistence_migration_v1"
  --campaign-id migration.slice:campaign.definition/journey
  --seed 5 --advance 2
  --section migration_pkg:migration.state
  --field migration.state:progress=250
  --out "${CT_CHECK_DIR}/old.save")

run_tool(create_migration_first 0 ${create_migration_args})
run_tool(create_migration_second 0 ${create_migration_args})
if(NOT create_migration_first STREQUAL create_migration_second)
  message(FATAL_ERROR "M9 legacy create output differs between identical runs")
endif()
check_output_hash("legacy create output" "${create_migration_first}"
  "8a8891e4edea40be282202e7d692bbd48eb904c648db1f48cdab5c6d8776b14c")
file(SIZE "${CT_CHECK_DIR}/old.save" legacy_save_size)
file(SHA256 "${CT_CHECK_DIR}/old.save" legacy_save_sha)
if(NOT legacy_save_size EQUAL 968 OR NOT legacy_save_sha STREQUAL
   "907241eb57ef7b6ed30a60a50ec9b4fb04abd0bc4ae15b7995aea648a904ae2c")
  message(FATAL_ERROR "M9 legacy save artifact mismatch: size=${legacy_save_size} sha=${legacy_save_sha}")
endif()
foreach(needle
    "format=ct-save-v1"
    "profile=migration_slice profile_version=1"
    "section namespace=migration.state owner=migration_pkg owner_version=1.0.0 schema=1 state=active fields=1"
    "field namespace=migration.state name=progress type=integer value=250"
    "create_boundary lifecycle=active ticks=2")
  string(FIND "${create_migration_first}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "M9 legacy create output is missing '${needle}'")
  endif()
endforeach()

set(migrate_args
  --command migrate
  --campaign-root "${CT_SOURCE_DIR}/campaigns/persistence_migration_v3"
  --campaign-id migration.slice:campaign.definition/journey
  --save "${CT_CHECK_DIR}/old.save"
  --out "${CT_CHECK_DIR}/new.save")
run_tool(migrate_first 0 ${migrate_args})
run_tool(migrate_second 0 ${migrate_args})
if(NOT migrate_first STREQUAL migrate_second)
  message(FATAL_ERROR "M9 migrate output differs between identical runs")
endif()
check_output_hash("migration output" "${migrate_first}"
  "cf286ab8a2c73b8fd5fa7b15180cb993ec88e7b60f563787c15cfc844b98c4dc")
file(SIZE "${CT_CHECK_DIR}/new.save" migrated_save_size)
file(SHA256 "${CT_CHECK_DIR}/new.save" migrated_save_sha)
if(NOT migrated_save_size EQUAL 994 OR NOT migrated_save_sha STREQUAL
   "f7c51b6aaa3a431a4813327aa7f75ce1c64111f2ff8bc404a890045119be33a4")
  message(FATAL_ERROR "M9 migrated save artifact mismatch: size=${migrated_save_size} sha=${migrated_save_sha}")
endif()
foreach(needle
    "compatibility disposition=compatible_after_migration loadable=1 migrated=1 inactive_retained=0 steps=2"
    "migration_step migration.state:v1->migration.state:v2"
    "migration_step migration.state:v2->migration.state:v3"
    "section namespace=migration.state owner=migration_pkg owner_version=3.0.0 schema=3 state=active fields=2"
    "field namespace=migration.state name=score type=integer value=5"
    "field namespace=migration.state name=steps type=integer value=100")
  string(FIND "${migrate_first}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "M9 migrate output is missing '${needle}'")
  endif()
endforeach()

run_tool(inspect_migrated 0 --command inspect --save "${CT_CHECK_DIR}/new.save")
check_output_hash("migrated inspect output" "${inspect_migrated}"
  "eaad69662395a8cf11e5b6fb7fbac478e6fba8d8483d0f091d0fb8ea2feaa623")
run_tool(load_migrated 0
  --command load
  --campaign-root "${CT_SOURCE_DIR}/campaigns/persistence_migration_v3"
  --campaign-id migration.slice:campaign.definition/journey
  --save "${CT_CHECK_DIR}/new.save")
check_output_hash("migrated load output" "${load_migrated}"
  "5bad8c61245eed7a0510c9af4828180a166b0838daab59d3a9a2ad6f586cf270")
run_tool(compatibility_migrated 0
  --command compatibility
  --campaign-root "${CT_SOURCE_DIR}/campaigns/persistence_migration_v3"
  --campaign-id migration.slice:campaign.definition/journey
  --save "${CT_CHECK_DIR}/old.save")
check_output_hash("legacy compatibility output" "${compatibility_migrated}"
  "1551089940aca9da751d8653ad7cde0b3db195b387ea2d0779d4a8a33556e2ef")
run_tool(continue_migrated 0
  --command continue
  --campaign-root "${CT_SOURCE_DIR}/campaigns/persistence_migration_v3"
  --campaign-id migration.slice:campaign.definition/journey
  --save "${CT_CHECK_DIR}/new.save" --advance 2)
check_output_hash("migrated continuation output" "${continue_migrated}"
  "ee7b68da72f37c7ca1f8e632bfd607720bbefc20b9d0657c27538e8b1dc3767e")

set(ct_create_args
  --command create
  --campaign-root "${CT_SOURCE_DIR}/campaigns/persistence_ct_slice"
  --campaign-id battle.ct:campaign.definition/skirmish
  --seed 42
  --grant battle.ct:script.definition/rules=rules.hook
  --section battle_ct_slice:battle.ct
  --field battle.ct:battles=2
  --field battle.ct:cleared=true
  --field battle.ct:last_location=outpost
  --field battle.ct:trophy=battle.ct:battle.equipment/blade
  --field battle.ct:wins=1
  --field battle.ct:streak=0
  --section mod_ct:mod.ct
  --field mod.ct:charge=4
  --field mod.ct:note=camp
  --field mod.ct:primed=true
  --root "${CT_CHECK_DIR}/saves" --slot one
  --out "${CT_CHECK_DIR}/ct.save")
run_tool(create_ct_first 0 ${ct_create_args})
file(REMOVE_RECURSE "${CT_CHECK_DIR}/saves")
file(REMOVE "${CT_CHECK_DIR}/ct.save")
run_tool(create_ct_second 0 ${ct_create_args})
if(NOT create_ct_first STREQUAL create_ct_second)
  message(FATAL_ERROR "M9 CT create output differs between identical runs")
endif()
# Second publication advances generation and retains the previous generation.
check_output_hash("CT published create output" "${create_ct_first}"
  "5c9976d507c103ccdcfe2fe451da75bf6a90fd4da3dc21745b3bb516590aeb6e")
file(SIZE "${CT_CHECK_DIR}/ct.save" ct_save_size)
file(SHA256 "${CT_CHECK_DIR}/ct.save" ct_save_sha)
if(NOT ct_save_size EQUAL 1721 OR NOT ct_save_sha STREQUAL
   "e72f9631000799a7698307da4a9858cc37ae1381eaee208319f2b264aaae3658")
  message(FATAL_ERROR "M9 CT save artifact mismatch: size=${ct_save_size} sha=${ct_save_sha}")
endif()

run_tool(inspect_ct 0 --command inspect --save "${CT_CHECK_DIR}/ct.save")
check_output_hash("CT inspect output" "${inspect_ct}"
  "3a871305c99517bef803d882ef514a068ebe41f8c6919d32b93970b17f48d36e")
run_tool(load_ct 0
  --command load
  --campaign-root "${CT_SOURCE_DIR}/campaigns/persistence_ct_slice"
  --campaign-id battle.ct:campaign.definition/skirmish
  --save "${CT_CHECK_DIR}/ct.save")
check_output_hash("CT load output" "${load_ct}"
  "451c5e946177827610d7489da36695ad3a628776417236567bd4c527b44c7946")
run_tool(compatibility_ct 0
  --command compatibility
  --campaign-root "${CT_SOURCE_DIR}/campaigns/persistence_ct_slice"
  --campaign-id battle.ct:campaign.definition/skirmish
  --save "${CT_CHECK_DIR}/ct.save")
check_output_hash("CT compatibility output" "${compatibility_ct}"
  "8018af5e4d777abf0b737b065a2527b9983813e03d47be4d3471d8cb49112b46")
run_tool(continue_ct 0
  --command continue
  --campaign-root "${CT_SOURCE_DIR}/campaigns/persistence_ct_slice"
  --campaign-id battle.ct:campaign.definition/skirmish
  --save "${CT_CHECK_DIR}/ct.save" --advance 2)
check_output_hash("CT continuation output" "${continue_ct}"
  "e88537415c4431fc49050954b0277ab7b912f66290f23beaf9da07af4851f383")
run_tool(diagnostics_ct 0
  --command diagnostics
  --root "${CT_CHECK_DIR}/saves"
  --campaign-id battle.ct:campaign.definition/skirmish --slot one)
check_output_hash("CT slot diagnostics output" "${diagnostics_ct}"
  "a5979662178f4a26ed950c3a4b8bc89c997cbb277c7ba552f69a574db89d9518")
run_tool(recover_ct 0
  --command recover
  --root "${CT_CHECK_DIR}/saves"
  --campaign-id battle.ct:campaign.definition/skirmish --slot one)
string(FIND "${recover_ct}" "recover action=0 recovered=0 generation=1 cleanup_complete=1" position)
if(position EQUAL -1)
  message(FATAL_ERROR "M9 recovery output is missing expected idle classification: ${recover_ct}")
endif()
foreach(needle
    "publication disposition=not_committed boundary_crossed=0 generation=0"
    "synchronization=not_attempted")
  string(FIND "${recover_ct}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "M9 recovery output is missing publication classification '${needle}': ${recover_ct}")
  endif()
endforeach()
check_output_hash("CT recovery output" "${recover_ct}"
  "24f7378538d762b7acb7c393adb7aa49d526f6411f153bfd18d0cde9e9bc5884")

# Structured refusal diagnostics: newer saved schema evaluated against older destination.
run_tool(future_refusal 1
  --command compatibility
  --campaign-root "${CT_SOURCE_DIR}/campaigns/persistence_migration_v1"
  --campaign-id migration.slice:campaign.definition/journey
  --save "${CT_CHECK_DIR}/new.save")
foreach(needle "loadable=0" "diagnostic category=" "code=save.unsupported_schema")
  string(FIND "${future_refusal}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "M9 structured refusal output is missing '${needle}': ${future_refusal}")
  endif()
endforeach()

message(STATUS "M9 persistence headless reproducibility check passed")
