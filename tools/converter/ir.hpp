#pragma once

#include "conversion_types.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

/// @brief Converter-local typed semantic model for supported source families.
namespace CT::Conversion
{

/// @brief One recovered field place record.
struct PlaceModel final
{
  /// @brief Zero-based source place index.
  std::uint16_t index{0};
  /// @brief First ground tile-set value.
  std::uint8_t groundSet{0};
  /// @brief Second ground tile-set value.
  std::uint8_t overSet{0};
  /// @brief Palette selection value.
  std::uint8_t colours{0};
  /// @brief Auxiliary place attribute byte.
  std::uint8_t extra{0};
  /// @brief Referenced layout index.
  std::uint16_t layoutIndex{0};
  /// @brief Referenced event-script number.
  std::uint16_t scriptNumber{0};
  /// @brief Left boundary coordinate.
  std::uint8_t left{0};
  /// @brief Top boundary coordinate.
  std::uint8_t top{0};
  /// @brief Right boundary coordinate.
  std::uint8_t right{0};
  /// @brief Bottom boundary coordinate.
  std::uint8_t bottom{0};
  /// @brief True when unbounded place extents are declared.
  bool noLimits{false};
  /// @brief True when the place record and layout are structurally valid.
  bool valid{false};
  /// @brief True when the place has at least one passable start cell.
  bool passable{false};
};

/// @brief One decoded layout reduced to conservative native grid passability.
struct LayoutModel final
{
  /// @brief Zero-based source layout index.
  std::uint16_t index{0};
  /// @brief True when the compressed layout decoded successfully.
  bool valid{false};
  /// @brief Grid width in cells.
  std::uint32_t width{0};
  /// @brief Grid height in cells.
  std::uint32_t height{0};
  /// @brief Count of cells whose ground properties are outside the supported subset.
  std::uint32_t unsupportedGroundCells{0};
  /// @brief Authored native map rows with conservative passability symbols.
  std::vector<std::string> rows{};
  /// @brief Per-cell ground property triples retained for extraction accounting.
  std::vector<std::array<std::uint8_t, 3>> groundProperties{};
};

/// @brief One recovered field exit.
struct ExitModel final
{
  /// @brief Source file offset of the exit record bytes.
  std::uint64_t sourceOffset{0};
  /// @brief Owning place index.
  std::uint16_t placeIndex{0};
  /// @brief Exit record index inside the place exit list.
  std::uint16_t recordIndex{0};
  /// @brief Source cell column.
  std::uint8_t column{0};
  /// @brief Source cell row.
  std::uint8_t row{0};
  /// @brief Connection length in cells.
  std::uint8_t length{1};
  /// @brief True when the connection runs downward.
  bool down{false};
  /// @brief Destination place index.
  std::uint16_t targetPlace{0};
  /// @brief Destination cell column.
  std::uint8_t toColumn{0};
  /// @brief Destination cell row.
  std::uint8_t toRow{0};
  /// @brief Facing byte recorded on the exit.
  std::uint8_t facing{0};
  /// @brief True when the exit maps to a supported single-cell same-world connection.
  bool valid{false};
};

/// @brief One recovered field chest object.
struct ChestModel final
{
  /// @brief Source file offset of the chest record bytes.
  std::uint64_t sourceOffset{0};
  /// @brief Owning place index.
  std::uint16_t placeIndex{0};
  /// @brief Object column.
  std::uint8_t column{0};
  /// @brief Object row.
  std::uint8_t row{0};
  /// @brief Recovered reward kind token.
  std::string holdsKind{};
  /// @brief Recovered reward value or item index.
  std::uint16_t what{0};
  /// @brief Deterministic chest number in source order.
  std::uint16_t number{0};
  /// @brief True when the source marker aliases another list entry.
  bool alias{false};
};

/// @brief One decoded dialogue text supported by the native plain-text subset.
struct TextModel final
{
  /// @brief Source file offset of the dialogue text bytes.
  std::uint64_t sourceOffset{0};
  /// @brief Encoded source byte length.
  std::uint32_t sourceSize{0};
  /// @brief Owning dialogue list index.
  std::uint8_t listIndex{0};
  /// @brief Entry index inside the dialogue list.
  std::uint16_t entryIndex{0};
  /// @brief Decoded UTF-8 text when converted.
  std::string text{};
  /// @brief True when the text belongs to the supported plain-text subset.
  bool converted{false};
};

/// @brief One supported event operation with semantic correspondence to native identity.
enum class ScriptOperationKind : std::uint8_t
{
  /// @brief Show dialogue in the default frame.
  ShowDialogue,
  /// @brief Show dialogue in the top frame.
  ShowDialogueTop,
  /// @brief Show dialogue in the bottom frame.
  ShowDialogueBottom,
  /// @brief Wait indefinitely after the preceding show operation.
  StayHereForever,
};

/// @brief One validated supported event operation.
struct ScriptOperation final
{
  /// @brief Semantic operation kind.
  ScriptOperationKind kind{ScriptOperationKind::ShowDialogue};
  /// @brief Selected dialogue list index.
  std::uint8_t textList{0};
  /// @brief Selected dialogue entry index.
  std::uint8_t textIndex{0};
};

/// @brief One unique supported entry function and all source slots that alias it.
struct ScriptFunctionModel final
{
  /// @brief Source script number.
  std::uint16_t scriptNumber{0};
  /// @brief Entry offset inside the decompressed script view.
  std::uint16_t entryOffset{0};
  /// @brief Source entry slots that resolve to this offset.
  std::vector<std::uint16_t> entrySlots{};
  /// @brief Validated operations in execution order.
  std::vector<ScriptOperation> operations{};
  /// @brief True when the function ends with a stay-here operation.
  bool usesStayHere{false};
};

/// @brief One recovered enemy core-attribute record.
struct EnemyModel final
{
  /// @brief Zero-based source enemy index.
  std::uint16_t index{0};
  /// @brief Recovered hit-point value.
  std::uint16_t hitPoints{0};
  /// @brief Recovered level value.
  std::uint8_t level{0};
  /// @brief Recovered stamina value.
  std::uint8_t stamina{0};
  /// @brief Recovered speed value.
  std::uint8_t speed{0};
  /// @brief Recovered magic value.
  std::uint8_t magic{0};
  /// @brief Recovered accuracy value.
  std::uint8_t accuracy{0};
  /// @brief Recovered evasion value.
  std::uint8_t evasion{0};
  /// @brief Recovered magic-defence value.
  std::uint8_t magicDefence{0};
  /// @brief Recovered attack value.
  std::uint8_t attack{0};
  /// @brief Recovered defence value.
  std::uint8_t defence{0};
};

/// @brief One recovered audio song metadata record.
struct AudioSongModel final
{
  /// @brief Source file offset of the song metadata block.
  std::uint64_t sourceOffset{0};
  /// @brief Length-prefixed source block size.
  std::uint32_t sourceSize{0};
  /// @brief Zero-based song index.
  std::uint8_t index{0};
  /// @brief Recovered track count.
  std::uint8_t trackCount{0};
};

/// @brief One recovered audio effect metadata record.
struct AudioEffectModel final
{
  /// @brief Source file offset of the effect metadata block.
  std::uint64_t sourceOffset{0};
  /// @brief Length-prefixed source block size.
  std::uint32_t sourceSize{0};
  /// @brief Zero-based effect index.
  std::uint16_t index{0};
  /// @brief Recovered track count.
  std::uint8_t trackCount{0};
};

/// @brief One recovered palette surface descriptor.
struct VisualPaletteModel final
{
  /// @brief Source colour-set index.
  std::uint8_t coloursIndex{0};
  /// @brief Logical palette surface width in presentation units.
  std::uint32_t width{0};
  /// @brief Logical palette surface height in presentation units.
  std::uint32_t height{0};
  /// @brief Recovered RGB colour strings in source order.
  std::vector<std::string> palette{};
  /// @brief True when the palette belongs to the supported metadata subset.
  bool converted{false};
};

/// @brief Converter-local semantic representation produced from one identified revision.
struct SemanticModel final
{
  /// @brief Recovered place records.
  std::vector<PlaceModel> places{};
  /// @brief Decoded layout records.
  std::vector<LayoutModel> layouts{};
  /// @brief Recovered field exits.
  std::vector<ExitModel> exits{};
  /// @brief Recovered field chests.
  std::vector<ChestModel> chests{};
  /// @brief Decoded dialogue texts.
  std::vector<TextModel> texts{};
  /// @brief Supported event entry functions.
  std::vector<ScriptFunctionModel> scriptFunctions{};
  /// @brief Recovered enemy records.
  std::vector<EnemyModel> enemies{};
  /// @brief Recovered song metadata records.
  std::vector<AudioSongModel> songs{};
  /// @brief Recovered effect metadata records.
  std::vector<AudioEffectModel> effects{};
  /// @brief Recovered palette descriptors.
  std::vector<VisualPaletteModel> palettes{};
  /// @brief Count of discovered dialogue text records.
  std::uint32_t dialogueTextDiscovered{0};
  /// @brief Count of examined dialogue text records.
  std::uint32_t dialogueTextExamined{0};
  /// @brief Count of script pointer entries examined.
  std::uint32_t scriptPointerCount{0};
  /// @brief Count of candidate script blocks selected from place references.
  std::uint32_t scriptCandidateCount{0};
  /// @brief Count of script entry functions discovered.
  std::uint32_t scriptFunctionDiscovered{0};
  /// @brief Count of script entry functions examined.
  std::uint32_t scriptFunctionExamined{0};
  /// @brief Count of place records discovered.
  std::uint32_t placesDiscovered{0};
  /// @brief Count of chest records discovered.
  std::uint32_t chestsDiscovered{0};
  /// @brief Count of palette records discovered.
  std::uint32_t palettesCount{0};
  /// @brief Count of song records discovered.
  std::uint32_t songCount{0};
  /// @brief Count of effect records discovered.
  std::uint32_t effectCount{0};
};

} // namespace CT::Conversion
