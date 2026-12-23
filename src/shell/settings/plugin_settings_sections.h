#pragma once

#include "scripting/plugin_i18n.h"
#include "shell/settings/settings_content_common.h"
#include "shell/settings/widget_settings_registry.h"
#include "ui/builders.h"
#include "ui/controls/flex.h"
#include "ui/controls/separator.h"
#include "ui/palette.h"
#include "ui/style.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace settings {

  // Translation markers are optional so
  // the same manifest also works with shells that only render a flat list.
  struct PluginSettingsSections {
    Flex& root;
    const scripting::PluginTranslationCatalog& translations;
    std::unordered_set<std::string>& expanded;
    float scale;
    bool expandInitially;

    std::string section;
    Flex* card = nullptr;
    std::unordered_set<std::string> hidden;
    std::unordered_map<std::string, std::size_t> dependentCounts;

    // Manifest visible_when names one parent, regardless of the triggering values.
    static const std::string* parentKey(const WidgetSettingSpec& spec) {
      return spec.visibleWhen && spec.visibleWhen->any.size() == 1 ? &spec.visibleWhen->any.front().key : nullptr;
    }

    // Count direct children across cards before filtering by current values.
    // Only advertise advanced children when the editor can display them.
    void countDependents(const std::vector<WidgetSettingSpec>& specs, bool showAdvanced) {
      for (const auto& spec : specs) {
        if (const auto* parent = parentKey(spec); parent && (!spec.advanced || showAdvanced)) {
          ++dependentCounts[*parent];
        }
      }
    }

    // The badge is informational, not a second toggle or a focus target.
    std::unique_ptr<Flex> dependencyBadge(const std::string& key) const {
      const auto count = dependentCounts.find(key);
      if (section.empty() || count == dependentCounts.end()) {
        return nullptr;
      }
      const auto color = colorSpecFromRole(ColorRole::OnSurfaceVariant);
      const float size = Style::fontSizeBody * scale;
      auto badge = ui::row({.align = FlexAlign::Center, .gap = Style::spaceXs * scale});
      badge->addChild(
          ui::glyph({.glyph = "git-branch", .glyphSize = size, .color = color, .width = size, .height = size})
      );
      badge->addChild(
          ui::label({.text = std::to_string(count->second), .fontSize = Style::fontSizeCaption * scale, .color = color})
      );
      return badge;
    }

    // Track only the current branch so nesting never reorders manifest fields.
    struct Branch {
      std::string key;
      Flex* container;
      Flex* children = nullptr;
    };
    std::vector<Branch> path;

    // Consecutive siblings share a single guide spanning their combined height.
    Flex* childColumn(Flex& parent) const {
      auto row = ui::row({.align = FlexAlign::Stretch, .gap = Style::spaceXs * scale});
      row->addChild(
          ui::separator({
              .color = colorSpecFromRole(ColorRole::OutlineVariant),
              .thickness = Style::borderWidth * scale,
              .spacing = Style::spaceXs * scale,
              .orientation = SeparatorOrientation::VerticalRule,
              .gradientEdges = false,
          })
      );
      Flex* column = nullptr;
      row->addChild(
          ui::column({
              .out = &column,
              .align = FlexAlign::Stretch,
              .gap = Style::spaceSm * scale,
              .flexGrow = 1.0F,
          })
      );
      parent.addChild(std::move(row));
      return column;
    }

    // Read section boundaries even on hidden fields, but defer creating a card
    // until its first visible control. A null result skips this control.
    Flex* destination(const WidgetSettingSpec& spec, bool visible) {
      const auto& key = spec.schema.key;
      const auto marker = "settings.section." + key;
      if (translations.has(marker)) {
        section = marker;
        card = nullptr;
        path.clear();
        if (expandInitially) {
          expanded.insert(section);
        }
      }
      if (section.empty()) {
        return visible ? &root : nullptr;
      }
      // In opt-in sections a stored value must not expose a child of a hidden
      // parent. Manifest visible_when references a single preceding field.
      const auto* parent = parentKey(spec);
      if (!visible || (parent && hidden.contains(*parent))) {
        hidden.insert(key);
        return nullptr;
      }
      if (card == nullptr) {
        card = addSettingsGroupCard({
            .parent = root,
            .group = section,
            .title = translations.translate(section),
            .scale = scale,
            .expandedGroups = expanded,
        });
      }
      // Dependencies outside this section affect visibility, not indentation.
      while (!path.empty() && (!parent || path.back().key != *parent)) {
        path.pop_back();
      }
      Flex* target = card;
      if (!path.empty()) {
        auto& branch = path.back();
        if (!branch.children) {
          branch.children = childColumn(*branch.container);
        }
        target = branch.children;
      }
      path.push_back({key, target});
      return target;
    }
  };

} // namespace settings
