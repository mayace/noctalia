#pragma once

#include "scripting/plugin_i18n.h"
#include "shell/settings/settings_content_common.h"
#include "shell/settings/widget_settings_registry.h"

#include <string>
#include <unordered_set>

namespace settings {

  // One pass over the ordered editor fields. Translation markers are optional so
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

    // Read section boundaries even on hidden fields, but defer creating a card
    // until its first visible control. A null result skips this control.
    Flex* destination(const WidgetSettingSpec& spec, bool visible) {
      const auto& key = spec.schema.key;
      const auto marker = "settings.section." + key;
      if (translations.has(marker)) {
        section = marker;
        card = nullptr;
        if (expandInitially) {
          expanded.insert(section);
        }
      }
      if (section.empty()) {
        return visible ? &root : nullptr;
      }
      // In opt-in sections a stored value must not expose a child of a hidden
      // parent. Manifest visible_when references a single preceding field.
      if (!visible
          || (spec.visibleWhen
              && spec.visibleWhen->any.size() == 1
              && hidden.contains(spec.visibleWhen->any.front().key))) {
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
      return card;
    }
  };

} // namespace settings
