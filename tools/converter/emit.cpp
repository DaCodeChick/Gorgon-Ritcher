#include "converter.hpp"
#include "converter_internal.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace CT::Conversion
{
namespace
{

constexpr std::size_t MaxPlacesPerWorld = 64u;
constexpr std::size_t MaxLayoutsPerWorld = 32u;
constexpr std::size_t MaxChestsPerWorld = 240u;
constexpr std::size_t MaxNativeObjectsPerWorld = 255u;

struct PackageText final
{
  std::string text{};
  std::size_t definitions{0};
};

struct WorldGroup final
{
  std::vector<std::size_t> places{};
  std::vector<std::uint16_t> layouts{};
  std::size_t chestCount{0};
};

struct ConnectionModel final
{
  std::uint8_t column{0};
  std::uint8_t row{0};
  std::uint16_t targetPlace{0};
  std::uint8_t toColumn{0};
  std::uint8_t toRow{0};
};

void AppendQuoted(std::string& out, std::string_view value)
{
  out.push_back('"');
  for (const char character : value)
  {
    if (character == '\\' || character == '"')
      out.push_back('\\');
    if (character == '\n')
    {
      out += "\\n";
      continue;
    }
    if (character == '\r')
    {
      out += "\\r";
      continue;
    }
    out.push_back(character);
  }
  out.push_back('"');
}

void StartPackage(PackageText& package, std::string_view name, std::string_view nameSpace,
                  const std::vector<std::pair<std::string, std::string>>& dependencies,
                  std::string_view persistenceProfile = {})
{
  package.text += "format ct-authored-content-v1\n";
  package.text += "package " + std::string(name) + "\n";
  package.text += "version 1.0.0\n";
  package.text += "contributor ct_converter\n";
  package.text += "namespace " + std::string(nameSpace) + "\n";
  for (const auto& [dependency, version] : dependencies)
    package.text += "dependency " + dependency + " =" + version + "\n";
  if (!persistenceProfile.empty())
    package.text += "persistence_profile " + std::string(persistenceProfile) + " 1\n";
  package.text += "\n";
}

void StartDefinition(PackageText& package, std::string_view id)
{
  package.text += "definition " + std::string(id) + "\n";
  ++package.definitions;
}

void EndDefinition(PackageText& package)
{
  package.text += "end\n\n";
}

void AppendLine(PackageText& package, std::string_view line)
{
  package.text += "  ";
  package.text += line;
  package.text += "\n";
}

void AppendLabel(PackageText& package, const std::string& label)
{
  std::string line = "label ";
  AppendQuoted(line, label);
  AppendLine(package, line);
}

void AppendDescription(PackageText& package, const std::string& description)
{
  std::string line = "description ";
  AppendQuoted(line, description);
  AppendLine(package, line);
}

std::uint64_t MappedOffset(const ConversionDescriptor& descriptor, std::uint32_t address)
{
  std::uint64_t offset = 0;
  const Core::Status status = FileOffsetForAddress(descriptor, address, offset);
  return status ? offset : 0u;
}

std::string WorldLocalName(std::uint64_t index)
{
  return "places_" + PadNumber(index, 3);
}

std::string WorldNamespace(const ConversionDescriptor& descriptor, std::uint64_t index)
{
  return descriptor.nativeNamespace + ".field.world_" + PadNumber(index, 3);
}

std::string WorldID(const ConversionDescriptor& descriptor, std::uint64_t index)
{
  return WorldNamespace(descriptor, index) + ":field.world/" + WorldLocalName(index);
}

std::string PresentationFontID(const ConversionDescriptor& descriptor)
{
  return descriptor.nativeNamespace + ".presentation.font:presentation.font/us_dialogue";
}

std::string TextNamespace(const ConversionDescriptor& descriptor, std::uint8_t listIndex)
{
  return descriptor.nativeNamespace + ".presentation.text_" + PadNumber(listIndex, 2);
}

std::string PlaceLocalName(std::uint64_t index)
{
  return "place_" + PadNumber(index, 3);
}

std::string LayoutLocalName(std::uint64_t index)
{
  return "layout_" + PadNumber(index, 3);
}

bool IsCellPassable(const SemanticModel& model, std::uint16_t layoutIndex, int column, int row)
{
  if (layoutIndex >= model.layouts.size())
    return false;
  const LayoutModel& layout = model.layouts[layoutIndex];
  if (!layout.valid || column < 0 || row < 0 || static_cast<std::uint32_t>(column) >= layout.width ||
      static_cast<std::uint32_t>(row) >= layout.height)
    return false;
  return layout.rows[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)] == '.';
}

bool PlaceHasPassableCell(const SemanticModel& model, const PlaceModel& place)
{
  if (!place.valid || place.layoutIndex >= model.layouts.size())
    return false;
  const LayoutModel& layout = model.layouts[place.layoutIndex];
  for (const std::string& row : layout.rows)
    if (row.find('.') != std::string::npos)
      return true;
  return false;
}

bool FindStartCell(const SemanticModel& model, const PlaceModel& place, const std::vector<const ChestModel*>& chests,
                   std::uint8_t& outColumn, std::uint8_t& outRow)
{
  if (!place.valid || place.layoutIndex >= model.layouts.size())
    return false;
  const LayoutModel& layout = model.layouts[place.layoutIndex];
  std::set<std::pair<int, int>> occupied;
  for (const ChestModel* chest : chests)
    occupied.emplace(static_cast<int>(chest->column), static_cast<int>(chest->row));
  for (std::uint32_t row = 0; row < layout.height; ++row)
    for (std::uint32_t column = 0; column < layout.width; ++column)
    {
      if (!IsCellPassable(model, place.layoutIndex, static_cast<int>(column), static_cast<int>(row)))
        continue;
      if (occupied.count({static_cast<int>(column), static_cast<int>(row)}) != 0u)
        continue;
      outColumn = static_cast<std::uint8_t>(column);
      outRow = static_cast<std::uint8_t>(row);
      return true;
    }
  return false;
}

std::string FunctionName(std::uint16_t scriptNumber, std::uint16_t entryOffset)
{
  std::string offset = Hex4(entryOffset);
  for (char& character : offset)
    if (character >= 'A' && character <= 'F')
      character = static_cast<char>(character - 'A' + 'a');
  return "field_" + PadNumber(scriptNumber, 3) + "_" + offset;
}

std::string TextLocalName(std::uint8_t listIndex, std::uint16_t entryIndex)
{
  return "dialogue_list" + PadNumber(listIndex, 2) + "_entry" + PadNumber(entryIndex, 4);
}
std::string TextNamespaceID(const ConversionDescriptor& descriptor, std::uint8_t listIndex, std::uint16_t entryIndex)
{
  return TextNamespace(descriptor, listIndex) + ":presentation.text/" + TextLocalName(listIndex, entryIndex);
}

std::string TextToken(std::uint8_t listIndex, std::uint16_t entryIndex)
{
  return "dialogue.list" + PadNumber(listIndex, 2) + ".entry" + PadNumber(entryIndex, 4);
}

std::string BuildFunctionSource(const ScriptFunctionModel& function)
{
  const std::string name = FunctionName(function.scriptNumber, function.entryOffset);
  std::string source = "-- Generated native event function for source script " + PadNumber(function.scriptNumber, 3) +
                       " function " + Hex4(function.entryOffset) + ".\n";
  source += "function " + name + "()\n";
  for (const ScriptOperation& operation : function.operations)
    source += "  host.presentation.emit(\"" + TextToken(operation.textList, operation.textIndex) + "\")\n";
  if (function.usesStayHere)
    source += "  while true do\n    host.wait(1)\n  end\n";
  source += "end\n\n";
  return source;
}

Core::Status EmitFieldPackage(const SemanticModel& model, const ConversionDescriptor& descriptor,
                              ConversionLimits limits, ConversionReport& report,
                              std::vector<std::pair<std::string, PackageText>>& packages)
{
  const std::string packagePrefix = NativeNamespaceToken(descriptor);
  const std::size_t placeCount = model.places.size();
  std::vector<std::vector<const ChestModel*>> chestsByPlace(placeCount);
  std::vector<std::vector<const ExitModel*>> exitsByPlace(placeCount);
  for (const ChestModel& chest : model.chests)
    if (chest.placeIndex < placeCount)
      chestsByPlace[chest.placeIndex].push_back(&chest);
  for (const ExitModel& exit : model.exits)
    if (exit.placeIndex < placeCount)
      exitsByPlace[exit.placeIndex].push_back(&exit);

  std::vector<WorldGroup> worlds;
  for (std::size_t index = 0; index < model.places.size(); ++index)
  {
    const PlaceModel& place = model.places[index];
    if (!PlaceHasPassableCell(model, place))
      continue;
    const bool needNew = worlds.empty() || worlds.back().places.size() >= MaxPlacesPerWorld ||
                         worlds.back().chestCount + chestsByPlace[index].size() > MaxChestsPerWorld ||
                         (std::find(worlds.back().layouts.begin(), worlds.back().layouts.end(), place.layoutIndex) ==
                            worlds.back().layouts.end() &&
                          worlds.back().layouts.size() >= MaxLayoutsPerWorld);
    if (needNew)
      worlds.emplace_back();
    WorldGroup& world = worlds.back();
    world.places.push_back(index);
    world.chestCount += chestsByPlace[index].size();
    if (std::find(world.layouts.begin(), world.layouts.end(), place.layoutIndex) == world.layouts.end())
      world.layouts.push_back(place.layoutIndex);
  }

  std::uint64_t placeConverted = 0;
  std::uint64_t mapBlocksEmitted = 0;
  std::uint64_t exitConverted = 0;
  std::uint64_t exitUnsupported = 0;
  std::uint64_t chestConverted = 0;
  std::uint64_t chestRefusedEmission = 0;

  for (std::size_t worldIndex = 0; worldIndex < worlds.size(); ++worldIndex)
  {
    const WorldGroup& group = worlds[worldIndex];
    const std::string worldID = WorldID(descriptor, worldIndex);
    std::set<std::uint16_t> placeSet;
    for (const std::size_t placeIndex : group.places)
      placeSet.insert(static_cast<std::uint16_t>(placeIndex));
    std::uint16_t startPlace = 0;
    std::uint8_t startColumn = 0;
    std::uint8_t startRow = 0;
    bool foundStart = false;
    for (const std::size_t placeIndex : group.places)
    {
      if (FindStartCell(model, model.places[placeIndex], chestsByPlace[placeIndex], startColumn, startRow))
      {
        startPlace = static_cast<std::uint16_t>(placeIndex);
        foundStart = true;
        break;
      }
    }
    if (!foundStart)
    {
      DiagnosticEntry diagnostic;
      diagnostic.family = "field_places";
      diagnostic.record = "world_" + PadNumber(worldIndex, 3);
      diagnostic.category = DiagnosticCategory::MissingNativeCapability;
      diagnostic.stage = "native_emit";
      diagnostic.refused = true;
      diagnostic.detail = "world has no free passable start cell";
      diagnostic.limitation = "world_start_cell_unavailable";
      AddDiagnostic(report, limits, std::move(diagnostic));
      for (const std::size_t placeIndex : group.places)
        chestRefusedEmission += chestsByPlace[placeIndex].size();
      continue;
    }

    PackageText package;
    const std::string fieldPackageName = packagePrefix + "_field_world_" + PadNumber(worldIndex, 3);
    StartPackage(package, fieldPackageName, WorldNamespace(descriptor, worldIndex), {});
    std::vector<std::vector<ConnectionModel>> connections(group.places.size());
    for (std::size_t localIndex = 0; localIndex < group.places.size(); ++localIndex)
    {
      const std::size_t placeIndex = group.places[localIndex];
      const PlaceModel& place = model.places[placeIndex];
      std::set<std::pair<int, int>> usedSourceCells;
      for (const ExitModel* exit : exitsByPlace[placeIndex])
      {
        const PlaceModel& target = model.places[exit->targetPlace];
        if (placeSet.count(exit->targetPlace) == 0u || !target.valid ||
            !IsCellPassable(model, place.layoutIndex, exit->column, exit->row) ||
            !IsCellPassable(model, target.layoutIndex, exit->toColumn, exit->toRow) ||
            usedSourceCells.count({exit->column, exit->row}) != 0u)
        {
          ++exitUnsupported;
          continue;
        }
        usedSourceCells.emplace(exit->column, exit->row);
        ConnectionModel connection;
        connection.column = exit->column;
        connection.row = exit->row;
        connection.targetPlace = exit->targetPlace;
        connection.toColumn = exit->toColumn;
        connection.toRow = exit->toRow;
        connections[localIndex].push_back(connection);
        ++exitConverted;
        AddProvenance(report, limits,
                      MakeDerivedProvenance(
                        worldID, "field.world", "exit_connection_v1", "connection", "E4_rom_backed", "field_exit",
                        "place_" + PadNumber(exit->placeIndex, 3) + "_exit_" + PadNumber(exit->recordIndex, 3),
                        exit->sourceOffset, 7u, "exit_table", "", "single_cell_destination_no_facing_or_extent"));
      }
    }

    std::vector<std::string> objectLines;
    std::size_t objectCount = 0;
    for (std::size_t localIndex = 0; localIndex < group.places.size(); ++localIndex)
    {
      const std::size_t placeIndex = group.places[localIndex];
      const PlaceModel& place = model.places[placeIndex];
      std::set<std::pair<int, int>> usedPositions;
      if (placeIndex == startPlace)
        usedPositions.emplace(startColumn, startRow);
      for (const ChestModel* chest : chestsByPlace[placeIndex])
      {
        const bool valid = IsCellPassable(model, place.layoutIndex, chest->column, chest->row) &&
                           usedPositions.count({chest->column, chest->row}) == 0u &&
                           objectCount < MaxNativeObjectsPerWorld;
        if (!valid)
        {
          ++chestRefusedEmission;
          DiagnosticEntry diagnostic;
          diagnostic.family = "field_chests";
          diagnostic.record = "chest_" + PadNumber(chest->placeIndex, 3) + "_" + PadNumber(chest->number, 3);
          diagnostic.hasRange = true;
          diagnostic.offset = chest->sourceOffset;
          diagnostic.size = 4u;
          diagnostic.category = objectCount >= MaxNativeObjectsPerWorld ? DiagnosticCategory::ResourceExhausted
                                                                        : DiagnosticCategory::KnownUnsupportedConstruct;
          diagnostic.stage = "native_emit";
          diagnostic.refused = true;
          diagnostic.detail = "chest position is outside passable free cells or exceeds the world object bound";
          diagnostic.limitation = "chest_position_refused";
          AddDiagnostic(report, limits, std::move(diagnostic));
          continue;
        }
        usedPositions.emplace(chest->column, chest->row);
        ++objectCount;
        ++chestConverted;
        const std::string objectName = "chest_" + PadNumber(placeIndex, 3) + "_" + PadNumber(chest->number, 3);
        objectLines.push_back("  object " + objectName + "\n");
        objectLines.push_back("    label \"Converted chest object " + PadNumber(placeIndex, 3) + " " +
                              PadNumber(chest->number, 3) + "\"\n");
        objectLines.push_back("    place " + PlaceLocalName(placeIndex) + "\n");
        objectLines.push_back("    position " + Number(chest->column) + " " + Number(chest->row) + "\n");
        objectLines.push_back("    blocking true\n");
        objectLines.push_back("    persistent true\n");
        objectLines.push_back("    interact none\n");
        objectLines.push_back("  end\n");
        AddProvenance(report, limits,
                      MakeDerivedProvenance(
                        worldID, "field.world", "chest_object_v1", "placement", "E4_rom_backed", "field_chest",
                        "chest_" + PadNumber(chest->placeIndex, 3) + "_" + PadNumber(chest->number, 3),
                        chest->sourceOffset, 4u, "chest_table", "", "position_and_persistence_only_reward_not_mapped"));
      }
    }

    StartDefinition(package, worldID);
    AppendLabel(package, "Converted world " + PadNumber(worldIndex, 3));
    AppendDescription(package,
                      "Generated native field world with conservative coarse maps and converted placement semantics.");
    AppendLine(package, "start " + PlaceLocalName(startPlace) + " " + Number(startColumn) + " " + Number(startRow));
    AppendLine(package, "leader hero");
    std::vector<std::uint16_t> sortedLayouts = group.layouts;
    std::sort(sortedLayouts.begin(), sortedLayouts.end());
    for (const std::uint16_t layoutIndex : sortedLayouts)
    {
      const LayoutModel& layout = model.layouts[layoutIndex];
      AppendLine(package, "map " + LayoutLocalName(layoutIndex));
      AppendLine(package, "  label \"Converted map layout " + PadNumber(layoutIndex, 3) + "\"");
      AppendLine(package, "  width " + Number(layout.width));
      AppendLine(package, "  height " + Number(layout.height));
      for (const std::string& row : layout.rows)
      {
        std::string line = "  row ";
        AppendQuoted(line, row);
        AppendLine(package, line);
      }
      AppendLine(package, "end");
      ++mapBlocksEmitted;
      AddProvenance(report, limits,
                    MakeDerivedProvenance(worldID, "field.world", "layout_coarse_grid_v1", "geometry", "E4_rom_backed",
                                          "field_layout", "layout_" + PadNumber(layoutIndex, 3),
                                          MappedOffset(descriptor, descriptor.layoutPointerTableAddress) +
                                            static_cast<std::uint64_t>(layoutIndex) * 3u,
                                          3u, "layout_pointer_table", "layout_stream",
                                          "coarse_grid_geometry_not_original_collision"));
    }
    for (std::size_t localIndex = 0; localIndex < group.places.size(); ++localIndex)
    {
      const std::size_t placeIndex = group.places[localIndex];
      const PlaceModel& place = model.places[placeIndex];
      AppendLine(package, "place " + PlaceLocalName(placeIndex));
      AppendLine(package, "  label \"Converted place " + PadNumber(placeIndex, 3) + "\"");
      AppendLine(package, "  map " + LayoutLocalName(place.layoutIndex));
      for (const ConnectionModel& connection : connections[localIndex])
        AppendLine(package, "  connect " + Number(connection.column) + " " + Number(connection.row) + " to " +
                              PlaceLocalName(connection.targetPlace) + " at " + Number(connection.toColumn) + " " +
                              Number(connection.toRow));
      AppendLine(package, "end");
      ++placeConverted;
      AddProvenance(report, limits,
                    MakeSourceProvenance(
                      worldID, "field.world", "place_map_v1", "placement", "E4_rom_backed", "field_place",
                      "place_" + PadNumber(placeIndex, 3),
                      MappedOffset(descriptor, descriptor.placeTableAddress) + placeIndex * descriptor.placeRecordBytes,
                      descriptor.placeRecordBytes, "", "", "coarse_cell_passability_and_scaffolding"));
    }
    AppendLine(package, "actor hero");
    AppendLine(package, "  label \"Converted leader placeholder\"");
    AppendLine(package, "  role leader");
    AppendLine(package, "  persistent true");
    AppendLine(package, "  place none");
    AppendLine(package, "  position none");
    AppendLine(package, "  facing south");
    AppendLine(package, "  interact none");
    AppendLine(package, "end");
    for (const std::string& line : objectLines)
      package.text += line;
    EndDefinition(package);
    AddProvenance(report, limits,
                  MakeGeneratedProvenance(worldID, "field.world", "campaign_scaffold_v1", "map_scaffold",
                                          "E3_authored_scaffold", "leader_actor_and_world_container_generated"));
    packages.emplace_back(fieldPackageName, std::move(package));
  }

  if (exitUnsupported > 0u)
  {
    DiagnosticEntry diagnostic;
    diagnostic.family = "field_exits";
    diagnostic.record = "aggregate";
    diagnostic.category = DiagnosticCategory::MissingNativeCapability;
    diagnostic.stage = "native_emit";
    diagnostic.refused = true;
    diagnostic.detail = "exits outside same-world passable connections were refused";
    diagnostic.limitation = "same_world_single_cell_connections_only";
    AddDiagnostic(report, limits, std::move(diagnostic));
  }
  if (exitConverted > 0u)
  {
    DiagnosticEntry diagnostic;
    diagnostic.family = "field_exits";
    diagnostic.record = "aggregate";
    diagnostic.category = DiagnosticCategory::KnownUnsupportedConstruct;
    diagnostic.stage = "native_emit";
    diagnostic.refused = false;
    diagnostic.detail = "native connections omit source facing and multi-tile exit extent";
    diagnostic.limitation = "exit_facing_extent_not_converted";
    AddDiagnostic(report, limits, std::move(diagnostic));
  }
  if (CoverageRow* row = FindCoverageRow(report, "field_places"); row != nullptr)
  {
    const std::uint64_t total = placeCount;
    row->converted = placeConverted;
    row->refused = 0;
    row->unsupported = total > placeConverted ? total - placeConverted : 0u;
    if (row->supported < placeConverted)
      row->supported = placeConverted;
    row->nativeRecords = placeConverted;
    row->provenanceCovered = placeConverted;
    row->validated = placeConverted;
  }
  if (CoverageRow* row = FindCoverageRow(report, "field_layouts"); row != nullptr)
  {
    row->nativeRecords = mapBlocksEmitted;
    row->provenanceCovered = mapBlocksEmitted;
    row->validated = mapBlocksEmitted;
  }
  if (CoverageRow* row = FindCoverageRow(report, "field_exits"); row != nullptr)
  {
    const std::uint64_t extractedSupported = row->supported;
    row->converted = exitConverted;
    row->unsupported = extractedSupported > exitConverted ? extractedSupported - exitConverted : 0u;
    row->nativeRecords = exitConverted;
    row->provenanceCovered = exitConverted;
    row->validated = exitConverted;
  }
  if (CoverageRow* row = FindCoverageRow(report, "field_chests"); row != nullptr)
  {
    const std::uint64_t nonAlias = model.chests.size();
    row->supported = nonAlias;
    row->converted = chestConverted;
    row->refused += chestRefusedEmission;
    row->nativeRecords = chestConverted;
    row->provenanceCovered = chestConverted;
    row->validated = chestConverted;
  }
  return Core::Status::Ok();
}

Core::Status EmitPresentationPackages(const SemanticModel& model, const ConversionDescriptor& descriptor,
                                      ConversionLimits limits, ConversionReport& report, PackageText& fontPackage,
                                      PackageText& presentationPackage,
                                      std::vector<std::pair<std::string, PackageText>>& textPackages,
                                      std::string& firstTextID, std::string& firstVisualID)
{
  const std::string packagePrefix = NativeNamespaceToken(descriptor);
  PackageText& package = presentationPackage;
  const std::string fontID = PresentationFontID(descriptor);
  StartDefinition(fontPackage, fontID);
  AppendLabel(fontPackage, "Converted dialogue coverage font");
  AppendDescription(
    fontPackage, "Generated font coverage descriptor for the supported text subset; glyph bitmaps are not converted.");
  AppendLine(fontPackage, "family converted_dialogue");
  AppendLine(fontPackage, "style regular");
  AppendLine(fontPackage, "proportional true");
  AppendLine(fontPackage, "ascent 12");
  AppendLine(fontPackage, "descent 4");
  AppendLine(fontPackage, "glyph 32 126");
  AppendLine(fontPackage, "glyph 8217 8217");
  AppendLine(fontPackage, "glyph 8230 8230");
  AppendLine(fontPackage, "glyph 8734 8734");
  AppendLine(fontPackage, "glyph 9825 9825");
  AppendLine(fontPackage, "glyph 9834 9834");
  AppendLine(fontPackage, "requirement standard.proportional_text 1");
  AppendLine(fontPackage, "requirement standard.utf8_text 1");
  EndDefinition(fontPackage);
  AddProvenance(report, limits,
                MakeDerivedUnrangedProvenance(fontID, "presentation.font", "font_coverage_v1", "glyph_coverage",
                                              "E4_rom_backed_and_research", "font_coverage", "us_dialogue_coverage",
                                              "glyph_bitmaps_not_converted"));
  if (CoverageRow* row = FindCoverageRow(report, "font_glyphs"); row != nullptr)
  {
    row->nativeRecords = 1;
    row->provenanceCovered = 1;
    row->validated = 1;
  }

  std::vector<std::string> visuals;
  for (const VisualPaletteModel& palette : model.palettes)
  {
    if (!palette.converted)
      continue;
    const std::string local = "palette_" + PadNumber(palette.coloursIndex, 3);
    const std::string visualID = descriptor.nativeNamespace + ".presentation:presentation.visual/" + local;
    visuals.push_back(visualID);
    StartDefinition(package, visualID);
    AppendLabel(package, "Converted palette surface " + PadNumber(palette.coloursIndex, 3));
    AppendDescription(package,
                      "Indexed palette metadata surface derived from one recovered colour set; pixel and tile payloads "
                      "are not converted.");
    AppendLine(package, "kind layer");
    AppendLine(package, "width " + Number(palette.width));
    AppendLine(package, "height " + Number(palette.height));
    AppendLine(package, "color_mode indexed");
    for (const std::string& colour : palette.palette)
      AppendLine(package, "palette " + colour);
    AppendLine(package, "requirement core.layers 1");
    EndDefinition(package);
    AddProvenance(
      report, limits,
      MakeDerivedProvenance(visualID, "presentation.visual", "palette_visual_v1", "palette_metadata", "E4_rom_backed",
                            "field_palette", "palette_" + PadNumber(palette.coloursIndex, 3),
                            MappedOffset(descriptor, descriptor.paletteTableAddress) +
                              static_cast<std::uint64_t>(palette.coloursIndex) * descriptor.paletteBytes,
                            descriptor.paletteBytes, "palette_table", "", "palette_values_only_no_pixels_or_tiles"));
  }
  if (!visuals.empty())
    firstVisualID = visuals.front();
  if (CoverageRow* row = FindCoverageRow(report, "field_palettes"); row != nullptr)
  {
    row->nativeRecords = visuals.size();
    row->provenanceCovered = visuals.size();
    row->validated = visuals.size();
  }

  std::vector<std::string> texts;
  std::map<std::uint8_t, PackageText> textPackagesByList;
  for (const TextModel& text : model.texts)
  {
    if (!text.converted)
      continue;
    const std::string local = TextLocalName(text.listIndex, text.entryIndex);
    const std::string textID = TextNamespaceID(descriptor, text.listIndex, text.entryIndex);
    texts.push_back(textID);
    auto iterator = textPackagesByList.find(text.listIndex);
    if (iterator == textPackagesByList.end())
    {
      PackageText splitPackage;
      StartPackage(splitPackage, packagePrefix + "_presentation_text_" + PadNumber(text.listIndex, 2),
                   TextNamespace(descriptor, text.listIndex), {{packagePrefix + "_presentation_font", "1.0.0"}});
      iterator = textPackagesByList.emplace(text.listIndex, std::move(splitPackage)).first;
    }
    PackageText& textPackage = iterator->second;
    StartDefinition(textPackage, textID);
    AppendLabel(textPackage,
                "Converted dialogue list " + PadNumber(text.listIndex, 2) + " entry " + PadNumber(text.entryIndex, 4));
    AppendDescription(textPackage,
                      "Converted dialogue text in the supported plain glyph, newline and common-word subset.");
    AppendLine(textPackage, "key " + local);
    AppendLine(textPackage, "family dialogue");
    AppendLine(textPackage, "default_locale en");
    std::string textLine = "default_text ";
    AppendQuoted(textLine, text.text);
    AppendLine(textPackage, textLine);
    AppendLine(textPackage, "fallback_locale en");
    AppendLine(textPackage, "font " + fontID);
    AppendLine(textPackage, "alignment left");
    AppendLine(textPackage, "max_width 32");
    AppendLine(textPackage, "max_lines 4");
    AppendLine(textPackage, "requirement core.text 1");
    AppendLine(textPackage, "requirement standard.utf8_text 1");
    EndDefinition(textPackage);
    AddProvenance(report, limits,
                  MakeSourceProvenance(
                    textID, "presentation.text", "dialogue_text_v1", "text_content", "E4_rom_backed", "dialogue_text",
                    "list_" + PadNumber(text.listIndex, 2) + "_entry_" + PadNumber(text.entryIndex, 4),
                    text.sourceOffset, text.sourceSize, "dialogue_text_lists", "dialogue_text_record",
                    "plain_text_subset_no_control_sequences"));
  }
  for (auto& [listIndex, textPackage] : textPackagesByList)
    textPackages.emplace_back(packagePrefix + "_presentation_text_" + PadNumber(listIndex, 2), std::move(textPackage));
  if (!texts.empty())
    firstTextID = texts.front();
  if (CoverageRow* row = FindCoverageRow(report, "dialogue_texts"); row != nullptr)
  {
    row->nativeRecords = texts.size();
    row->provenanceCovered = texts.size();
    row->validated = texts.size();
  }

  for (const AudioSongModel& song : model.songs)
  {
    const std::string local = "song_" + PadNumber(song.index, 3);
    const std::string audioID = descriptor.nativeNamespace + ".presentation:presentation.audio/" + local;
    StartDefinition(package, audioID);
    AppendLabel(package, "Converted music resource " + PadNumber(song.index, 3));
    AppendDescription(package,
                      "Metadata-only music descriptor from one recovered resource index; no playback sequence or "
                      "sample payload is included.");
    AppendLine(package, "kind music");
    AppendLine(package, "representation metadata");
    EndDefinition(package);
    AddProvenance(report, limits,
                  MakeDerivedProvenance(audioID, "presentation.audio", "audio_metadata_v1", "resource_metadata",
                                        "E4_rom_backed", "audio_song", "song_" + PadNumber(song.index, 3),
                                        song.sourceOffset, song.sourceSize, "song_pointer_table",
                                        "length_prefixed_song_block", "metadata_only_no_playback_sequence"));
  }
  if (CoverageRow* row = FindCoverageRow(report, "audio_songs"); row != nullptr)
  {
    row->nativeRecords = model.songs.size();
    row->provenanceCovered = model.songs.size();
    row->validated = model.songs.size();
  }
  for (const AudioEffectModel& effect : model.effects)
  {
    const std::string local = "effect_" + PadNumber(effect.index, 3);
    const std::string audioID = descriptor.nativeNamespace + ".presentation:presentation.audio/" + local;
    StartDefinition(package, audioID);
    AppendLabel(package, "Converted sound resource " + PadNumber(effect.index, 3));
    AppendDescription(package,
                      "Metadata-only sound descriptor from one recovered resource index; no playback sequence or "
                      "sample payload is included.");
    AppendLine(package, "kind sound_effect");
    AppendLine(package, "representation metadata");
    EndDefinition(package);
    AddProvenance(report, limits,
                  MakeDerivedProvenance(audioID, "presentation.audio", "audio_metadata_v1", "resource_metadata",
                                        "E4_rom_backed", "audio_effect", "effect_" + PadNumber(effect.index, 3),
                                        effect.sourceOffset, effect.sourceSize, "effect_set_table",
                                        "length_prefixed_effect_set_block", "metadata_only_no_playback_sequence"));
  }
  if (CoverageRow* row = FindCoverageRow(report, "audio_effects"); row != nullptr)
  {
    row->nativeRecords = model.effects.size();
    row->provenanceCovered = model.effects.size();
    row->validated = model.effects.size();
  }

  if (!texts.empty() && !visuals.empty())
  {
    const std::string sceneID = descriptor.nativeNamespace + ".presentation:presentation.scene/converted_stage";
    const std::string uiID = descriptor.nativeNamespace + ".presentation:presentation.ui/converted_dialogue";
    const std::string cueID = descriptor.nativeNamespace + ".presentation:presentation.cue/converted_audio";
    const std::string showID = descriptor.nativeNamespace + ".presentation:presentation.show/us_preview";
    StartDefinition(package, sceneID);
    AppendLabel(package, "Converted presentation stage");
    AppendDescription(package, "Generated logical presentation scene for converted native content.");
    AppendLine(package, "backdrop 000000");
    AppendLine(package, "camera 0 0 100 0 0 640 360");
    AppendLine(package, "transition cut 0");
    AppendLine(package, "layer base");
    AppendLine(package, "  visual " + firstVisualID);
    AppendLine(package, "  position 0 0");
    AppendLine(package, "  order 0");
    AppendLine(package, "  opacity 255");
    AppendLine(package, "  parallax 100");
    AppendLine(package, "  visible true");
    AppendLine(package, "  blend alpha");
    AppendLine(package, "end");
    EndDefinition(package);
    StartDefinition(package, uiID);
    AppendLabel(package, "Converted dialogue interface");
    AppendDescription(package, "Generated logical dialogue UI element bound to the first converted text.");
    AppendLine(package, "initial_focus none");
    AppendLine(package, "requirement core.ui 1");
    AppendLine(package, "element dialogue");
    AppendLine(package, "  kind label");
    AppendLine(package, "  rect 16 300 400 60");
    AppendLine(package, "  order 10");
    AppendLine(package, "  visible true");
    AppendLine(package, "  focusable false");
    AppendLine(package, "  action none");
    AppendLine(package, "  text " + firstTextID);
    AppendLine(package, "  visual none");
    AppendLine(package, "end");
    EndDefinition(package);
    StartDefinition(package, cueID);
    AppendLabel(package, "Converted audio cue timeline");
    AppendDescription(package, "Generated logical cue timeline with no playback steps for metadata-only resources.");
    AppendLine(package, "requirement core.audio_cue 1");
    AppendLine(package, "entry 0 stop_music none 0 0 false");
    EndDefinition(package);
    StartDefinition(package, showID);
    AppendLabel(package, "Converted presentation preview");
    AppendDescription(package, "Generated top-level presentation binding for converted text and palette metadata.");
    AppendLine(package, "scene " + sceneID);
    AppendLine(package, "ui " + uiID);
    AppendLine(package, "cue " + cueID);
    AppendLine(package, "text " + firstTextID);
    AppendLine(package, "font " + fontID);
    AppendLine(package, "default_locale en");
    AppendLine(package, "fallback_locale en");
    EndDefinition(package);
    AddProvenance(report, limits,
                  MakeGeneratedProvenance(sceneID, "presentation.scene", "presentation_scaffold_v1",
                                          "presentation_binding", "E3_authored_scaffold",
                                          "synthetic_integration_scaffold_not_original_scene"));
    AddProvenance(report, limits,
                  MakeGeneratedProvenance(uiID, "presentation.ui", "presentation_scaffold_v1", "presentation_binding",
                                          "E3_authored_scaffold", "synthetic_integration_scaffold_not_original_scene"));
    AddProvenance(report, limits,
                  MakeGeneratedProvenance(cueID, "presentation.cue", "presentation_scaffold_v1", "presentation_binding",
                                          "E3_authored_scaffold", "synthetic_integration_scaffold_not_original_scene"));
    AddProvenance(report, limits,
                  MakeGeneratedProvenance(showID, "presentation.show", "presentation_scaffold_v1",
                                          "presentation_binding", "E3_authored_scaffold",
                                          "synthetic_integration_scaffold_not_original_scene"));
  }
  return Core::Status::Ok();
}

Core::Status EmitBattlePackage(const SemanticModel& model, const ConversionDescriptor& descriptor,
                               ConversionLimits limits, ConversionReport& report, PackageText& package,
                               std::map<std::string, std::string>& outFiles)
{
  const std::string scriptID = descriptor.nativeNamespace + ".battle:script.definition/rules";
  const std::string profileID = descriptor.nativeNamespace + ".battle:battle.profile/ct_us_modeled";
  const std::string attributePrefix = descriptor.nativeNamespace + ".battle:battle.attribute/";
  const std::string actionID = descriptor.nativeNamespace + ".battle:battle.action/converted_probe";

  std::string rules =
    "-- Generated native battle rule callbacks for the modeled converted profile.\n"
    "function rules_main()\n"
    "end\n"
    "function attribute_final()\n"
    "  return nil\n"
    "end\n"
    "function action_eligible()\n"
    "  return true\n"
    "end\n"
    "function select_targets()\n"
    "  return nil\n"
    "end\n"
    "function schedule_gain()\n"
    "  return nil\n"
    "end\n"
    "function resolve_action()\n"
    "  return nil\n"
    "end\n"
    "function status_process()\n"
    "  return nil\n"
    "end\n"
    "function movement_policy()\n"
    "  return nil\n"
    "end\n"
    "function enemy_decision()\n"
    "  return nil\n"
    "end\n"
    "function victory_evaluate()\n"
    "  return nil\n"
    "end\n"
    "function reward_calculate()\n"
    "  return nil\n"
    "end\n"
    "function campaign_consequence()\n"
    "  return nil\n"
    "end\n"
    "function initialize()\n"
    "  return nil\n"
    "end\n";
  if (rules.size() > limits.maxGeneratedSourceBytes)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "conversion.generated_source_limit",
                               "generated battle rule source exceeds the configured byte limit");
  outFiles["scripts/battle_rules.luau"] = rules;

  StartDefinition(package, scriptID);
  AppendLabel(package, "Converted modeled battle rules");
  AppendDescription(package, "Generated pure capability-mediated rule callbacks for the modeled converted profile.");
  AppendLine(package, "source \"scripts/battle_rules.luau\"");
  AppendLine(package, "entry \"rules_main\"");
  AppendLine(package, "host_api 4");
  AppendLine(package, "capability rules.hook");
  EndDefinition(package);
  AddProvenance(report, limits,
                MakeGeneratedProvenance(scriptID, "script.definition", "battle_rules_scaffold_v1", "rules_binding",
                                        "E3_authored_scaffold", "generated_rules_scaffold_not_original_behavior"));

  StartDefinition(package, profileID);
  AppendLabel(package, "Converted US modeled battle profile");
  AppendDescription(package,
                    "Modeled battle profile with extracted enemy core attributes and generated authoring scaffolding. "
                    "Values are modeled interpretations, not verified original formulas.");
  AppendLine(package, "version 1");
  AppendLine(package, "script " + scriptID);
  AppendLine(package, "provider ct_like");
  AppendLine(package, "player_team party");
  AppendLine(package, "scheduling atb");
  AppendLine(package, "ready_threshold 100");
  AppendLine(package, "ready_reset 0");
  AppendLine(package, "initial_readiness 0");
  AppendLine(package, "party_max_active 3");
  AppendLine(package, "progression_xp_per_level 100");
  AppendLine(package, "progression_attribute " + attributePrefix + "level");
  for (const char* hook : {"attribute_final", "action_eligible", "select_targets", "schedule_gain", "resolve_action",
                           "status_process", "movement_policy", "enemy_decision", "victory_evaluate",
                           "reward_calculate", "campaign_consequence", "initialize"})
    AppendLine(package, "hook " + std::string(hook) + " " + std::string(hook));
  AppendLine(package, "outcome victory true");
  AppendLine(package, "outcome defeat false");

  struct AttributeSpec final
  {
    const char* local;
    const char* label;
    std::uint32_t minimum;
    std::uint32_t maximum;
    std::uint32_t initial;
  };
  static constexpr std::array<AttributeSpec, 10> Attributes = {{
    {"hp", "Hit Points", 0u, 65535u, 0u},
    {"level", "Level", 0u, 255u, 0u},
    {"stamina", "Stamina", 0u, 65535u, 0u},
    {"speed", "Speed", 0u, 65535u, 0u},
    {"magic", "Magic", 0u, 65535u, 0u},
    {"accuracy", "Accuracy", 0u, 65535u, 0u},
    {"evasion", "Evasion", 0u, 65535u, 0u},
    {"magic_defence", "Magic Defence", 0u, 65535u, 0u},
    {"attack", "Attack", 0u, 65535u, 0u},
    {"defence", "Defence", 0u, 65535u, 0u},
  }};
  for (const AttributeSpec& attribute : Attributes)
  {
    AppendLine(package, "attribute " + attributePrefix + attribute.local);
    AppendLine(package, "  label \"" + std::string(attribute.label) + "\"");
    AppendLine(package, "  range " + Number(attribute.minimum) + " " + Number(attribute.maximum));
    AppendLine(package, "  initial " + Number(attribute.initial));
    if (std::string_view(attribute.local) == "hp")
      AppendLine(package, "  defeat true");
    AppendLine(package, "end");
  }
  AppendLine(package, "action " + actionID);
  AppendLine(package, "  label \"Converted probe action\"");
  AppendLine(package, "  target enemy");
  AppendLine(package, "  cost " + attributePrefix + "hp 1");
  AppendLine(package, "  roll 4");
  AppendLine(package, "  move 0 0");
  AppendLine(package, "end");
  for (const EnemyModel& enemy : model.enemies)
  {
    AppendLine(package, "character " + descriptor.nativeNamespace + ".battle:battle.character/enemy_" +
                          PadNumber(enemy.index, 3));
    AppendLine(package, "  label \"Converted enemy " + PadNumber(enemy.index, 3) + "\"");
    const std::pair<const char*, std::uint32_t> values[10] = {
      {"hp", enemy.hitPoints},    {"level", enemy.level},
      {"stamina", enemy.stamina}, {"speed", enemy.speed},
      {"magic", enemy.magic},     {"accuracy", enemy.accuracy},
      {"evasion", enemy.evasion}, {"magic_defence", enemy.magicDefence},
      {"attack", enemy.attack},   {"defence", enemy.defence},
    };
    for (const auto& [attribute, value] : values)
      if (value != 0u)
        AppendLine(package, "  attribute " + attributePrefix + attribute + " " + Number(value));
    AppendLine(package, "  action " + actionID);
    AppendLine(package, "  tag converted_enemy");
    AppendLine(package, "end");
    AddProvenance(report, limits,
                  MakeDerivedProvenance(profileID, "battle.profile", "enemy_core_attributes_v1", "core_attributes",
                                        "E4_rom_backed", "enemy_record", "enemy_" + PadNumber(enemy.index, 3),
                                        MappedOffset(descriptor, descriptor.enemyTableAddress) +
                                          static_cast<std::uint64_t>(enemy.index) * descriptor.enemyRecordBytes,
                                        descriptor.enemyRecordBytes, "enemy_table", "",
                                        "modeled_core_attributes_not_original_formula"));
  }
  EndDefinition(package);
  AddProvenance(report, limits,
                MakeGeneratedProvenance(profileID, "battle.profile", "enemy_profile_scaffold_v1", "profile_scaffold",
                                        "E3_authored_scaffold", "profile_action_and_rules_scaffolding_generated"));
  if (CoverageRow* row = FindCoverageRow(report, "enemy_records"); row != nullptr)
  {
    row->nativeRecords = 1;
    row->provenanceCovered = 1;
    row->validated = 1;
  }
  return Core::Status::Ok();
}

Core::Status EmitScriptPackage(const SemanticModel& model, const ConversionDescriptor& descriptor,
                               ConversionLimits limits, ConversionReport& report, PackageText& package,
                               std::map<std::string, std::string>& outFiles)
{
  const std::string header = "-- Generated native event functions from the supported dialogue subset.\n";
  std::size_t fileIndex = 0;
  std::string currentPath;
  std::string currentSource;
  bool haveCurrent = false;
  const auto startFile = [&]()
  {
    currentPath = "scripts/field_events_" + PadNumber(fileIndex, 2) + ".luau";
    currentSource = header;
    haveCurrent = true;
  };
  for (const ScriptFunctionModel& function : model.scriptFunctions)
  {
    const std::string body = BuildFunctionSource(function);
    if (body.size() > limits.maxGeneratedSourceBytes)
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "conversion.generated_source_limit",
                                 "generated event source exceeds the configured byte limit");
    if (!haveCurrent)
      startFile();
    if (currentSource.size() + body.size() > limits.maxGeneratedSourceBytes)
    {
      outFiles[currentPath] = currentSource;
      ++fileIndex;
      startFile();
    }
    currentSource += body;
    const std::string name = FunctionName(function.scriptNumber, function.entryOffset);
    const std::string scriptID = descriptor.nativeNamespace + ".scripts:script.definition/" + name;
    const std::string eventID = descriptor.nativeNamespace + ".scripts:event.definition/" + name;
    StartDefinition(package, scriptID);
    AppendLabel(package,
                "Converted event function " + PadNumber(function.scriptNumber, 3) + " " + Hex4(function.entryOffset));
    AppendDescription(package,
                      "Generated Luau preserving supported dialogue presentation operations for source script " +
                        PadNumber(function.scriptNumber, 3) + " function " + Hex4(function.entryOffset) + ".");
    AppendLine(package, "source \"" + currentPath + "\"");
    AppendLine(package, "entry \"" + name + "\"");
    AppendLine(package, "host_api 3");
    AppendLine(package, "capability presentation.emit");
    if (function.usesStayHere)
      AppendLine(package, "capability wait.request");
    EndDefinition(package);
    StartDefinition(package, eventID);
    AppendLabel(package,
                "Converted event binding " + PadNumber(function.scriptNumber, 3) + " " + Hex4(function.entryOffset));
    AppendDescription(package, "Generated campaign-scoped event binding for converted function " +
                                 PadNumber(function.scriptNumber, 3) + " " + Hex4(function.entryOffset) + ".");
    AppendLine(package, "trigger converted_" + name);
    AppendLine(package, "context campaign");
    AppendLine(package, "script " + scriptID);
    EndDefinition(package);
    const std::uint64_t rangeOffset = MappedOffset(descriptor, descriptor.scriptPointerTableAddress) +
                                      static_cast<std::uint64_t>(function.scriptNumber) * 3u;
    const std::string sourceRecord =
      "script_" + PadNumber(function.scriptNumber, 3) + "_entry_" + Hex4(function.entryOffset);
    AddProvenance(report, limits,
                  MakeDerivedProvenance(scriptID, "script.definition", "event_function_luau_v1", "script_behavior",
                                        "E4_rom_backed", "field_event_script", sourceRecord, rangeOffset, 3u,
                                        "script_pointer_table", "script_stream", "dialogue_presentation_subset_only"));
    AddProvenance(report, limits,
                  MakeDerivedProvenance(eventID, "event.definition", "event_trigger_wrapper_v1", "trigger_binding",
                                        "E4_rom_backed_and_authored_wrapper", "field_event_script", sourceRecord,
                                        rangeOffset, 3u, "script_pointer_table", "script_stream",
                                        "generated_trigger_binding"));
  }
  if (haveCurrent)
    outFiles[currentPath] = currentSource;
  if (CoverageRow* row = FindCoverageRow(report, "field_event_entries"); row != nullptr)
  {
    row->nativeRecords = model.scriptFunctions.size();
    row->provenanceCovered = model.scriptFunctions.size();
    row->validated = model.scriptFunctions.size();
  }
  if (CoverageRow* row = FindCoverageRow(report, "field_event_scripts"); row != nullptr)
  {
    row->nativeRecords = model.scriptFunctions.size();
    row->provenanceCovered = model.scriptFunctions.size();
    row->validated = model.scriptFunctions.size();
  }
  return Core::Status::Ok();
}

} // namespace

Core::Status EmitNativeContent(const SemanticModel& model, const ConversionDescriptor& descriptor,
                               ConversionLimits limits, ConversionReport& report,
                               std::map<std::string, std::string>& outFiles)
{
  if (Core::Status status = ValidateDescriptor(descriptor, ConversionLimits{}); !status)
    return status;
  InitializeCoverageRows(report);
  outFiles.clear();
  const std::string nativeNamespace = descriptor.nativeNamespace;
  const std::string packagePrefix = NativeNamespaceToken(descriptor);

  PackageText base;
  const std::string campaignID = nativeNamespace + ".core:campaign.definition/us_reference";
  const std::string bootstrapID = nativeNamespace + ".core:campaign.bootstrap/start";
  const std::string stageID = nativeNamespace + ".core:campaign.stage/exploration";
  const std::string counterID = nativeNamespace + ".core:campaign.counter/progress";
  const std::string flagID = nativeNamespace + ".core:campaign.flag/started";
  StartDefinition(base, campaignID);
  AppendLabel(base, "Converted US reference campaign");
  AppendDescription(base, "Generated native campaign binding for converted content and integration scaffolding.");
  AppendLine(base, "profile \"" + packagePrefix + "_converted\"");
  AppendLine(base, "root " + packagePrefix + "_base");
  AppendLine(base, "bootstrap " + bootstrapID);
  EndDefinition(base);
  StartDefinition(base, bootstrapID);
  AppendLabel(base, "Converted campaign start");
  AppendLine(base, "stage " + stageID);
  const bool hasWorlds = std::any_of(model.places.begin(), model.places.end(),
                                     [&model](const PlaceModel& place) { return PlaceHasPassableCell(model, place); });
  if (hasWorlds)
    AppendLine(base, "field " + WorldID(descriptor, 0));
  const bool hasConvertedText =
    std::any_of(model.texts.begin(), model.texts.end(), [](const TextModel& text) { return text.converted; });
  const bool hasConvertedPalette = std::any_of(model.palettes.begin(), model.palettes.end(),
                                               [](const VisualPaletteModel& palette) { return palette.converted; });
  if (hasConvertedText && hasConvertedPalette)
    AppendLine(base, "presentation " + nativeNamespace + ".presentation:presentation.show/us_preview");
  AppendLine(base, "initial_counter " + counterID + " 0");
  AppendLine(base, "initial_flag " + flagID + " false");
  EndDefinition(base);
  StartDefinition(base, stageID);
  AppendLabel(base, "Converted exploration stage");
  AppendDescription(base, "Generated stage with no original transition semantics.");
  EndDefinition(base);
  StartDefinition(base, counterID);
  AppendLabel(base, "Converted progress counter");
  AppendLine(base, "minimum 0");
  AppendLine(base, "maximum 65535");
  AppendLine(base, "initial 0");
  EndDefinition(base);
  StartDefinition(base, flagID);
  AppendLabel(base, "Converted start flag");
  EndDefinition(base);
  AddProvenance(report, limits,
                MakeGeneratedProvenance(campaignID, "campaign.definition", "campaign_scaffold_v1", "campaign_metadata",
                                        "E3_authored_scaffold", "generated_campaign_entry_not_original_story"));
  AddProvenance(report, limits,
                MakeGeneratedProvenance(bootstrapID, "campaign.bootstrap", "campaign_scaffold_v1", "campaign_metadata",
                                        "E3_authored_scaffold", "generated_campaign_entry_not_original_story"));
  AddProvenance(report, limits,
                MakeGeneratedProvenance(stageID, "campaign.stage", "campaign_scaffold_v1", "campaign_metadata",
                                        "E3_authored_scaffold", "generated_stage_not_original_story"));
  AddProvenance(report, limits,
                MakeGeneratedProvenance(counterID, "campaign.counter", "campaign_scaffold_v1", "campaign_metadata",
                                        "E3_authored_scaffold", "generated_counter_not_original_story"));
  AddProvenance(report, limits,
                MakeGeneratedProvenance(flagID, "campaign.flag", "campaign_scaffold_v1", "campaign_metadata",
                                        "E3_authored_scaffold", "generated_flag_not_original_story"));

  std::vector<std::pair<std::string, PackageText>> fieldPackages;
  if (Core::Status status = EmitFieldPackage(model, descriptor, limits, report, fieldPackages); !status)
    return status;

  PackageText fontPackage;
  StartPackage(fontPackage, packagePrefix + "_presentation_font", nativeNamespace + ".presentation.font", {});
  std::vector<std::pair<std::string, std::string>> presentationDependencies = {
    {packagePrefix + "_presentation_font", "1.0.0"}};
  std::set<std::uint8_t> convertedTextLists;
  for (const TextModel& text : model.texts)
    if (text.converted)
      convertedTextLists.insert(text.listIndex);
  for (const std::uint8_t listIndex : convertedTextLists)
    presentationDependencies.emplace_back(packagePrefix + "_presentation_text_" + PadNumber(listIndex, 2), "1.0.0");
  PackageText presentation;
  StartPackage(presentation, packagePrefix + "_presentation", nativeNamespace + ".presentation",
               presentationDependencies);
  std::vector<std::pair<std::string, PackageText>> textPackages;
  std::string firstTextID;
  std::string firstVisualID;
  if (Core::Status status = EmitPresentationPackages(model, descriptor, limits, report, fontPackage, presentation,
                                                     textPackages, firstTextID, firstVisualID);
      !status)
    return status;

  PackageText battle;
  StartPackage(battle, packagePrefix + "_battle", nativeNamespace + ".battle", {});
  if (Core::Status status = EmitBattlePackage(model, descriptor, limits, report, battle, outFiles); !status)
    return status;

  PackageText scripts;
  StartPackage(scripts, packagePrefix + "_scripts", nativeNamespace + ".scripts", {});
  if (Core::Status status = EmitScriptPackage(model, descriptor, limits, report, scripts, outFiles); !status)
    return status;

  std::vector<std::pair<std::string, std::string>> baseDependencies;
  for (const auto& [fieldPackageName, fieldPackage] : fieldPackages)
    baseDependencies.emplace_back(fieldPackageName, "1.0.0");
  baseDependencies.emplace_back(packagePrefix + "_presentation", "1.0.0");
  baseDependencies.emplace_back(packagePrefix + "_battle", "1.0.0");
  baseDependencies.emplace_back(packagePrefix + "_scripts", "1.0.0");
  PackageText baseManifest;
  StartPackage(baseManifest, packagePrefix + "_base", nativeNamespace + ".core", baseDependencies,
               packagePrefix + "_converted");
  base.text = baseManifest.text + base.text;

  outFiles[packagePrefix + "_base.ctpkg"] = base.text;
  for (const auto& [fieldPackageName, fieldPackage] : fieldPackages)
    outFiles[fieldPackageName + ".ctpkg"] = fieldPackage.text;
  outFiles[packagePrefix + "_presentation_font.ctpkg"] = fontPackage.text;
  outFiles[packagePrefix + "_presentation.ctpkg"] = presentation.text;
  for (const auto& [textPackageName, textPackage] : textPackages)
    outFiles[textPackageName + ".ctpkg"] = textPackage.text;
  outFiles[packagePrefix + "_battle.ctpkg"] = battle.text;
  outFiles[packagePrefix + "_scripts.ctpkg"] = scripts.text;

  std::size_t totalDefinitions =
    base.definitions + fontPackage.definitions + presentation.definitions + battle.definitions + scripts.definitions;
  std::vector<const PackageText*> packageList = {&base, &fontPackage, &presentation, &battle, &scripts};
  for (const auto& [name, package] : fieldPackages)
  {
    (void)name;
    totalDefinitions += package.definitions;
    packageList.push_back(&package);
  }
  for (const auto& [name, package] : textPackages)
  {
    (void)name;
    totalDefinitions += package.definitions;
    packageList.push_back(&package);
  }
  for (const PackageText* package : packageList)
    if (package->definitions > limits.maxNativeDefinitionsPerPackage)
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "conversion.native_package_limit",
                                 "native package definition count exceeds the configured limit");
  if (totalDefinitions > limits.maxNativeDefinitionsTotal)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "conversion.native_total_limit",
                               "native definition count exceeds the configured limit");
  if (report.provenanceLimitExceeded || report.provenance.size() > limits.maxProvenanceRecords)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "conversion.provenance_limit",
                               "provenance record count exceeds the configured limit");
  if (report.diagnosticsLimitExceeded || report.diagnostics.size() > limits.maxDiagnostics)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "conversion.diagnostic_limit",
                               "diagnostic count exceeds the configured limit");
  if (outFiles.size() > limits.maxOutputFiles)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "conversion.output_file_limit",
                               "output file count exceeds the configured limit");
  std::sort(report.provenance.begin(), report.provenance.end(),
            [](const ProvenanceEntry& left, const ProvenanceEntry& right)
            {
              return std::tie(left.nativeID, left.transformation, left.component, left.source.family,
                              left.source.record, left.source.offset) <
                     std::tie(right.nativeID, right.transformation, right.component, right.source.family,
                              right.source.record, right.source.offset);
            });
  std::sort(report.diagnostics.begin(), report.diagnostics.end(),
            [](const DiagnosticEntry& left, const DiagnosticEntry& right)
            {
              return std::tie(left.family, left.record, left.offset, left.category, left.detail) <
                     std::tie(right.family, right.record, right.offset, right.category, right.detail);
            });
  return Core::Status::Ok();
}

} // namespace CT::Conversion
