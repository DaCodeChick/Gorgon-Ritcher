#!/usr/bin/env python3
"""Focused regression tests for the first-party C++ naming verifier.

The tests construct throwaway repository-shaped fixtures under a temporary
directory and run the real verifier command line against them. They prove that
conforming code passes, known bad declarations and acronym variants fail with
actionable locations and rule names, comments/strings are ignored, external
interface namespaces are preserved, and documented exceptions are honored.
"""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import textwrap
import unittest
from pathlib import Path

VERIFIER = Path(__file__).with_name("check_naming.py")

GOOD_HEADER = textwrap.dedent(
    """\
    #pragma once
    #include <cstddef>
    #include <cstdint>

    // EntityId romPath bad_name inside a comment is ignored.
    namespace CT::ContentIO
    {
    constexpr std::size_t MaxVMHeapSize = 64 * 1024;
    constexpr std::uint32_t DefaultRNGSeed = 12345;
    extern int activeSession;

    enum class ErrorCategory : std::uint8_t
    {
      Validation = 0,
      ResourceExhausted = 3,
      InternalError = 7
    };

    enum class VMStatus
    {
      Ready,
      Running,
      MemoryExhausted
    };

    enum class SchedulingPolicy
    {
      ATB,
      Round
    };

    union SemanticValue
    {
      std::int64_t integerValue;
      double floatValue;
    };

    template <typename ValueType, std::size_t Capacity>
    concept Serializable = requires(ValueType valueType) { valueType; };

    template <typename ValueType, std::size_t Capacity>
    using EntityID = ValueType;

    struct ParticipantState
    {
      std::int64_t currentHP{0};
      std::uint64_t entityID{0};
      static constexpr std::size_t MaxParticipants = 64;
    };

    class BattleSession final
    {
    public:
      [[nodiscard]] constexpr std::uint64_t GetEntityID() const noexcept { return sessionID_; }
      [[nodiscard]] constexpr std::uint64_t GetHostAPIVersion() const noexcept { return hostAPIVersion_; }
      [[nodiscard]] constexpr std::size_t GetVMHeapSize() const noexcept { return vmHeapSize_; }
      [[nodiscard]] constexpr std::uint32_t GetRNGState() const noexcept { return rngState_; }
      [[nodiscard]] constexpr const char* LoadROM() const noexcept { return romPath_; }

    protected:
      std::size_t participantCount_{0};

    private:
      std::uint64_t sessionID_{0};
      std::uint32_t hostAPIVersion_{1};
      std::size_t vmHeapSize_{0};
      std::uint32_t rngState_{0};
      const char* romPath_{nullptr};
      static constexpr std::size_t MaxParticipants = 64;
    };

    inline const char* GetTextToken()
    {
      return "entityId bad_name kMaxParticipants inside a string";
    }

    inline void CreateSession(int actionIndex)
    {
      const std::size_t participantCount = static_cast<std::size_t>(actionIndex);
      const auto entityID = const_cast<std::size_t&>(participantCount);
      (void)entityID;
      auto [iterator, inserted] = std::pair<int, bool>{0, true};
      const auto callback = [&probe = inserted, actionIndex](int value) -> bool
      {
        return value > 0 && probe;
      };
      (void)callback;
      for (int i = 0; i < 2; ++i)
      {
        (void)i;
      }
      try
      {
        (void)CreateSession(0);
      }
      catch (const std::exception& error)
      {
        (void)error;
      }
    }

    inline void *GetRawText()
    {
      return static_cast<void *>(nullptr);
    }

    struct LuauAllocState final
    {
      std::size_t allocatedBytes{0};
      std::uint32_t allocatedVMState{0};
    };

    struct EnTTRegistryValue final
    {
      int registryValue{0};
    };

    struct FNV1a64Hasher final
    {
      std::uint64_t value{0};
    };

    inline constexpr std::uint64_t FNV1a64(std::uint64_t value)
    {
      return value;
    }

    inline constexpr std::uint64_t FNV1a64OffsetBasis = 14695981039346656037ULL;
    }

    namespace std
    {
    template <>
    struct hash<CT::ContentIO::ParticipantState>
    {
      std::size_t operator()(const CT::ContentIO::ParticipantState& value) const noexcept
      {
        return value.entityID;
      }
    };
    }

    extern "C"
    {
    int external_callback_name(int value);
    }
    """
)

BAD_HEADER = textwrap.dedent(
    """\
    #pragma once
    #include <cstddef>
    #include <cstdint>

    namespace ct
    {
    namespace CT::content_io
    {
    class bad_class
    {
    public:
      int currentHP_;
      void get_value();
      void GetEntityId();
      void LoadRom();
      void GetRngState();
      void ValidateUtf8();
      void CreateVm();
      void InitializeSdl();
      void GetHostApiVersion();
      void ResolveNpcAction();
      void calculateCRC32();
    protected:
      int protectedValue;
    private:
      int privateValue;
      int BadPrivate_;
      static constexpr std::size_t kMaxValue = 1;
    };

    struct EntityId
    {
    };

    union bad_union
    {
      int value;
    };

    enum class error_category
    {
      bad_value,
      GoodValue
    };

    enum class GoodEnum
    {
      badEnumerator,
      GoodEnumerator
    };

    enum class SchedulingPolicy
    {
      Atb,
      Round
    };

    template <typename value_type, std::size_t count>
    concept bad_concept = true;

    using entity_id = int;
    constexpr std::size_t kMaxParticipants = 64;
    constexpr std::size_t max_participants = 64;
    constexpr std::size_t MAX_PARTICIPANTS = 64;
    constexpr std::size_t BadConstant_ = 64;
    extern int active_session;

    void make_value(int BadParam, int entityId, int rOMPath, int hostApiVersion)
    {
      int snake_case = 0;
      int vMState = 0;
      int rNGSeed = 0;
      int nPCDefinition = 0;
      int global_state = 0;
      std::uint64_t entityIdValue = 0;
      const auto goodLambda = [&](int action_index) { return action_index; };
      const auto badCapture = [bad_capture = 1]() { return bad_capture; };
      auto [bad_binding, goodBinding] = std::pair<int, int>{1, 2};
      for (int item_index = 0; item_index < 2; ++item_index)
      {
        (void)item_index;
      }
      try
      {
        (void)snake_case;
      }
      catch (const std::exception& error_info)
      {
        (void)error_info;
      }
      void (*BadCallback)(int) = nullptr;
      (void)BadCallback;
      (void)vMState;
      (void)rNGSeed;
      (void)nPCDefinition;
      (void)global_state;
      (void)entityIdValue;
      (void)goodLambda;
      (void)badCapture;
      (void)bad_binding;
      (void)goodBinding;
      // EntityId romPath bad_name inside a comment is ignored.
      const char* literal = "entityId bad_name kMaxParticipants inside a string";
      (void)literal;
      (void)BadParam;
      (void)entityId;
      (void)rOMPath;
      (void)hostApiVersion;
    }

    #define ct_bad_macro(x) ((x) + 1)
    #define CT_GOOD_MACRO(BadParam) (BadParam)
    }
    }
    """
)


class NamingVerifierTests(unittest.TestCase):
    def make_root(self) -> Path:
        root = Path(tempfile.mkdtemp(prefix="ct_naming_test_"))
        self.addCleanup(lambda: subprocess.run(["rm", "-rf", str(root)], check=False))
        for directory in (
            "include/ct/demo",
            "include/ct/demo/BadDir",
            "src/demo",
            "tests",
            "tools",
            "verification/naming",
        ):
            (root / directory).mkdir(parents=True, exist_ok=True)
        (root / "verification/naming/naming_exceptions.json").write_text(
            json.dumps({"version": 1, "exceptions": []}), encoding="utf-8"
        )
        return root

    def run_verifier(self, root: Path, *extra: str):
        return subprocess.run(
            [
                sys.executable,
                str(VERIFIER),
                "--root",
                str(root),
                *extra,
            ],
            text=True,
            capture_output=True,
            check=False,
        )

    @staticmethod
    def finding_lines(output: str) -> list[str]:
        return [line for line in output.splitlines() if ": error: [" in line]

    def test_conforming_code_passes_and_external_interfaces_are_preserved(self):
        root = self.make_root()
        (root / "include/ct/demo/good_names.hpp").write_text(GOOD_HEADER, encoding="utf-8")
        (root / "src/demo/good_source.cpp").write_text(
            "#include <ct/demo/good_names.hpp>\n"
            "namespace CT::ContentIO\n"
            "{\n"
            "inline void GoodFunction(int value)\n"
            "{\n"
            "  (void)value;\n"
            "}\n"
            "}\n",
            encoding="utf-8",
        )
        result = self.run_verifier(root)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(self.finding_lines(result.stdout), [])
        self.assertIn("ct_naming_check: first-party C++ identifiers conform", result.stdout)

    def test_bad_declarations_and_acronyms_fail_with_actionable_locations(self):
        root = self.make_root()
        (root / "include/ct/demo/bad_names.hpp").write_text(BAD_HEADER, encoding="utf-8")
        (root / "include/ct/demo/BadFilename.hpp").write_text(
            "#pragma once\nnamespace CT::BadDir {}\n", encoding="utf-8"
        )
        (root / "include/ct/demo/BadDir/another_bad.hpp").write_text(
            "#pragma once\nnamespace CT::BadDir { inline int goodName = 1; }\n",
            encoding="utf-8",
        )
        result = self.run_verifier(root)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        lines = self.finding_lines(result.stdout)
        combined = "\n".join(lines)
        expected = [
            "[namespace-case] 'ct'",
            "[namespace-case] 'content_io'",
            "[type-case] 'bad_class'",
            "[type-case] 'bad_union'",
            "[enum-case] 'error_category'",
            "[enumerator-case] 'bad_value'",
            "[enumerator-case] 'badEnumerator'",
            "[acronym-case] 'Atb'",
            "[concept-case] 'bad_concept'",
            "[type-case] 'entity_id'",
            "[acronym-case] 'EntityId'",
            "[acronym-case] 'GetEntityId'",
            "[acronym-case] 'LoadRom'",
            "[acronym-case] 'GetRngState'",
            "[acronym-case] 'ValidateUtf8'",
            "[acronym-case] 'CreateVm'",
            "[acronym-case] 'InitializeSdl'",
            "[acronym-case] 'GetHostApiVersion'",
            "[acronym-case] 'ResolveNpcAction'",
            "[acronym-case] 'entityId'",
            "[acronym-case] 'rOMPath'",
            "[acronym-case] 'vMState'",
            "[acronym-case] 'rNGSeed'",
            "[acronym-case] 'nPCDefinition'",
            "[acronym-case] 'hostApiVersion'",
            "[acronym-case] 'entityIdValue'",
            "[method-case] 'get_value'",
            "[method-case] 'calculateCRC32'",
            "[function-case] 'make_value'",
            "[constant-case] 'kMaxValue'",
            "[constant-case] 'kMaxParticipants'",
            "[constant-case] 'max_participants'",
            "[constant-case] 'MAX_PARTICIPANTS'",
            "[constant-case] 'BadConstant_'",
            "[variable-case] 'active_session'",
            "[variable-case] 'snake_case'",
            "[variable-case] 'global_state'",
            "[variable-case] 'bad_binding'",
            "[variable-case] 'bad_capture'",
            "[variable-case] 'item_index'",
            "[variable-case] 'BadCallback'",
            "[parameter-case] 'BadParam'",
            "[parameter-case] 'action_index'",
            "[parameter-case] 'error_info'",
            "[macro-case] 'ct_bad_macro'",
            "[macro-parameter-case] 'BadParam'",
            "[template-parameter-case] 'value_type'",
            "[template-parameter-case] 'count'",
            "[public-member-suffix] 'currentHP_'",
            "[private-member-suffix] 'privateValue'",
            "[protected-member-suffix] 'protectedValue'",
            "[private-member-case] 'BadPrivate_'",
            "[filename-case] 'BadFilename'",
            "[directory-case] 'BadDir'",
        ]
        for fragment in expected:
            self.assertIn(fragment, combined, f"missing expected finding: {fragment}\n{combined}")
        self.assertIn("bad_names.hpp:", combined)
        self.assertNotIn("bad_name inside a comment", combined)
        self.assertNotIn("bad_name_kMax", combined)
        self.assertNotIn("inside a string", combined)
        self.assertNotIn("GoodValue", combined)
        self.assertNotIn("GoodEnumerator", combined)
        self.assertNotIn("GoodBinding", combined)
        self.assertNotIn("goodLambda", combined)

    def test_detail_namespaces_and_references_are_rejected(self):
        root = self.make_root()
        (root / "include/ct/demo/detail_names.hpp").write_text(
            textwrap.dedent(
                """\
                #pragma once

                namespace CT::ContentIO
                {
                inline void GoodUse() {}
                }

                namespace CT::Sim::Detail
                {
                class LegacyDetail final
                {
                public:
                  int value{0};
                };
                } // namespace CT::Sim::Detail

                namespace detail
                {
                inline void LowerDetail() {}
                }

                namespace entt::detail
                {
                struct ThirdPartyState final
                {
                  int value{0};
                };
                }

                namespace CT::Content
                {
                inline void UseLegacy()
                {
                  CT::Sim::Detail::LegacyDetail legacyDetail{};
                  entt::detail::ThirdPartyState thirdPartyState{};
                  int detail = 0;
                  (void)legacyDetail;
                  (void)thirdPartyState;
                  (void)detail;
                }
                }
                """
            ),
            encoding="utf-8",
        )
        result = self.run_verifier(root)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        lines = self.finding_lines(result.stdout)
        combined = "\n".join(lines)
        self.assertIn("[detail-namespace] 'Detail'", combined)
        self.assertIn("[detail-namespace] 'detail'", combined)
        self.assertIn("[namespace-case] 'detail'", combined)
        self.assertIn("[detail-namespace-reference] 'Detail'", combined)
        self.assertNotIn("ThirdPartyState", combined)
        self.assertNotIn("entt", combined)
        self.assertNotIn("legacyDetail", combined)
        self.assertNotIn("[detail-namespace-reference] 'detail'", combined)

    def test_cmake_namespaced_targets_and_aliases_are_enforced(self):
        good = self.make_root()
        (good / "include/ct/demo/cmake_good.hpp").write_text(
            textwrap.dedent(
                """\
                #pragma once
                namespace CT::Core { inline constexpr int GoodCoreValue = 1; }
                namespace CT::ContentIO { inline constexpr int GoodContentValue = 2; }
                namespace CT::Content { inline constexpr int GoodContentModelValue = 3; }
                namespace entt { namespace detail { struct ThirdPartyValue { int value{0}; }; } }
                """
            ),
            encoding="utf-8",
        )
        (good / "README.md").write_text(
            "Historical note: ct::core, CT::Sim::Detail and namespace Detail are not build inputs.\n",
            encoding="utf-8",
        )
        (good / "CMakeLists.txt").write_text(
            textwrap.dedent(
                """\
                cmake_minimum_required(VERSION 3.28)
                # Retired examples ct::core and CT::Sim::Detail are ignored in comments.
                add_library(ct_core STATIC src/core/status.cpp)
                add_library(CT::Core ALIAS ct_core)
                add_library(ct_content_model STATIC src/content/identity.cpp)
                add_library(CT::ContentModel ALIAS ct_content_model)
                add_library(ct_content_io STATIC src/content_io/authored_content.cpp)
                add_library(CT::ContentIO ALIAS ct_content_io)
                add_executable(ct_app src/app/main.cpp)
                add_executable(CT::App ALIAS ct_app)
                target_link_libraries(ct_app PRIVATE CT::Core CT::ContentModel CT::ContentIO)
                if(NOT dependency STREQUAL "CT::Core")
                endif()
                """
            ),
            encoding="utf-8",
        )
        (good / "tests/check_targets.cmake").write_text(
            "if(NOT dependency STREQUAL \"CT::ContentIO\")\nendif()\n", encoding="utf-8"
        )
        result = self.run_verifier(good)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(self.finding_lines(result.stdout), [])
        self.assertIn("4 CMake namespaced target aliases inspected", result.stdout)

        bad = self.make_root()
        (bad / "include/ct/demo/cmake_bad.hpp").write_text(
            textwrap.dedent(
                """\
                #pragma once
                namespace CT::Core { inline constexpr int BadCoreValue = 1; }
                namespace CT::ContentIO { inline constexpr int BadContentValue = 2; }
                """
            ),
            encoding="utf-8",
        )
        (bad / "CMakeLists.txt").write_text(
            textwrap.dedent(
                """\
                cmake_minimum_required(VERSION 3.28)
                add_library(ct_core STATIC src/core/status.cpp)
                add_library(ct::core ALIAS ct_core)
                add_library(ct_content_io STATIC src/content_io/authored_content.cpp)
                add_library(CT::ContentIo ALIAS ct_content_io)
                add_executable(ct_app src/app/main.cpp)
                target_link_libraries(ct_app PRIVATE ct::core CT::ContentIo CT::Missing)
                # comments ct::ignored CT::Sim::Detail are ignored
                """
            ),
            encoding="utf-8",
        )
        (bad / "README.md").write_text(
            "Historical docs may mention ct::core and namespace Detail without failing build checks.\n",
            encoding="utf-8",
        )
        result = self.run_verifier(bad)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        lines = self.finding_lines(result.stdout)
        combined = "\n".join(lines)
        self.assertIn("[cmake-target-namespace-case] 'ct::core'", combined)
        self.assertIn("[cmake-target-consistency] 'CT::ContentIo'", combined)
        self.assertIn("[cmake-target-unknown] 'CT::Missing'", combined)
        self.assertNotIn("ct::ignored", combined)
        self.assertNotIn("CT::Sim::Detail", combined)
        self.assertNotIn("README.md", combined)

    def test_exception_manifest_documents_legitimate_exception(self):
        root = self.make_root()
        (root / "tests/interface_test.cpp").write_text(
            "namespace CT::Test\n"
            "{\n"
            "void TestEntry(int external_parameter) { (void)external_parameter; }\n"
            "}\n",
            encoding="utf-8",
        )
        manifest = root / "verification/naming/custom_exceptions.json"
        manifest.write_text(
            json.dumps(
                {
                    "version": 1,
                    "exceptions": [
                        {
                            "path": "tests/interface_test.cpp",
                            "identifier": "external_parameter",
                            "rule": "parameter-case",
                            "reason": "Required identifier at an external test callback boundary.",
                        }
                    ],
                }
            ),
            encoding="utf-8",
        )
        failing = self.run_verifier(root)
        self.assertEqual(failing.returncode, 1, failing.stdout + failing.stderr)
        self.assertIn("[parameter-case] 'external_parameter'", failing.stdout)
        excepted = self.run_verifier(root, "--exceptions", str(manifest))
        self.assertEqual(excepted.returncode, 0, excepted.stdout + excepted.stderr)
        self.assertEqual(self.finding_lines(excepted.stdout), [])

    def test_exception_manifest_requires_a_reason(self):
        root = self.make_root()
        manifest = root / "verification/naming/bad_exceptions.json"
        manifest.write_text(
            json.dumps(
                {
                    "version": 1,
                    "exceptions": [
                        {"path": "tests/x.cpp", "identifier": "bad_name", "rule": "variable-case"}
                    ],
                }
            ),
            encoding="utf-8",
        )
        result = self.run_verifier(root, "--exceptions", str(manifest))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("require a reason", result.stderr + result.stdout)


if __name__ == "__main__":
    unittest.main()
