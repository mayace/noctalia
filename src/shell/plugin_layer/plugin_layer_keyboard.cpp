#include "shell/plugin_layer/plugin_layer.h"

#include "core/input/key_chord.h"
#include "render/scene/input_area.h"
#include "wayland/wayland_seat.h"

void PluginLayer::releaseCapturedKeys() {
  if (m_runtime && m_runtime->hasOnKey()) {
    for (const auto& [key, spec] : m_heldKeys) {
      (void)m_runtime->enqueueCallArgs("onKey", scripting::ScriptArgs{spec, false, false}, makeScriptSnapshot());
    }
  }
  m_heldKeys.clear();
}

bool PluginLayer::captureKey(const KeyboardEvent& event) {
  if (m_config.captureKeys.empty()
      || m_config.keyboard == scripting::PluginLayerKeyboard::None
      || !m_runtime
      || !m_runtime->hasOnKey()) {
    return false;
  }

  // Track physical keys so releasing a modifier first still ends the original chord.
  if (auto held = m_heldKeys.find(event.key); held != m_heldKeys.end()) {
    const auto& spec = held->second;
    if (!event.pressed) {
      (void)m_runtime->enqueueCallArgs("onKey", scripting::ScriptArgs{spec, false, false}, makeScriptSnapshot());
      m_heldKeys.erase(held);
    } else if (event.repeat) {
      (void)m_runtime->enqueueCallArgs(
          "onKey", scripting::ScriptArgs{spec, true, true}, makeScriptSnapshot(),
          {.coalesce = true, .droppable = true, .coalesceKey = "onKey-repeat-" + spec}
      );
    }
    return true;
  }
  if (!event.pressed || event.repeat || event.preedit) {
    return false;
  }
  const auto* focused = m_inputDispatcher.focusedArea();
  if (focused && focused->textInputClient() && isPlainPrintableKey(event.utf32, event.modifiers, event.preedit)) {
    return false;
  }
  for (const auto& [spec, chord] : m_config.captureKeys) {
    if (keyChordMatches(chord, event.sym, event.modifiers)) {
      m_heldKeys.emplace(event.key, spec);
      (void)m_runtime->enqueueCallArgs("onKey", scripting::ScriptArgs{spec, true, false}, makeScriptSnapshot());
      return true;
    }
  }
  return false;
}
