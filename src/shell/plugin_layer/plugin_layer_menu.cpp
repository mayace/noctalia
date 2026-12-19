#include "compositors/compositor_platform.h"
#include "config/config_service.h"
#include "shell/plugin_layer/plugin_layer.h"
#include "shell/tooltip/tooltip_manager.h"
#include "shell/wayland/layer_shell.h"
#include "ui/controls/context_menu_popup.h"
#include "ui/style.h"
#include "wayland/wayland_connection.h"
#include "wayland/wayland_seat.h"

#include <cmath>

// Child surfaces receive their own pointer events, including surface-less motion.
bool PluginLayer::dispatchMenuPointer(const PointerEvent& event) {
  if (!m_menu || !m_menu->isOpen()) {
    return false;
  }
  if (m_menu->onPointerEvent(event)) {
    return true;
  }
  // Like panel menus, consume an outside press instead of activating the control underneath.
  if (event.type == PointerEvent::Type::Button && event.pressed) {
    m_menu->close();
    return true;
  }
  return false;
}

// Discard queued requests as well as any deferred activation on the old popup.
void PluginLayer::invalidateMenu() {
  ++m_menuGeneration;
  m_menu.reset();
}

// Attach only to the layer that supplied the direct right-click serial.
void PluginLayer::openContextMenu(const scripting::ScriptContextMenuRequest& request) {
  if (!m_surface
      || !m_services.renderContext
      || !m_runtime
      || m_config.clickThrough
      || !request.pointer.serial
      || request.pointer.surfaceGeneration != m_menuGeneration) {
    return;
  }
  auto& wayland = m_services.platform.wayland();
  auto* parent = m_surface->wlSurface();
  TooltipManager::instance().forceDestroyForParent(m_surface->layerSurface());
  m_menu = std::make_unique<ContextMenuPopup>(wayland, *m_services.renderContext);
  if (m_services.config) {
    m_menu->setShadowConfig(m_services.config->config().shell.shadow);
  }

  std::vector<ContextMenuControlEntry> entries;
  std::vector<std::string> ids;
  for (const auto& item : request.items) {
    using Kind = scripting::ScriptContextMenuItemKind;
    entries.push_back(
        ContextMenuControlEntry{
            .id = item.kind == Kind::Action ? static_cast<std::int32_t>(ids.size()) : -1,
            .label = item.label,
            .enabled = item.enabled,
            .separator = item.kind == Kind::Separator,
            .header = item.kind == Kind::Header,
        }
    );
    if (item.badge) {
      entries.back().badge = ContextMenuBadge{item.badge->text, item.badge->fill};
    }
    if (item.kind == Kind::Action) {
      ids.push_back(item.id);
    }
  }
  // ContextMenuPopup cancels deferred activation when destroyed.
  m_menu->setOnActivate([this, ids = std::move(ids), fn = request.onActivate,
                         context = request.context](const ContextMenuControlEntry& entry) {
    if (entry.id < 0 || static_cast<std::size_t>(entry.id) >= ids.size()) {
      return;
    }
    scripting::ScriptArgs args{ids[static_cast<std::size_t>(entry.id)]};
    if (context) {
      args.push_back(*context);
    }
    (void)m_runtime->enqueueCallArgs(fn, std::move(args), makeScriptSnapshot());
  });
  const float scale = contentScale();
  m_menu->open(
      ContextMenuPopupRequest{
          .entries = std::move(entries),
          .maxMenuWidth = Style::menuAutoMaxWidth * scale,
          .contentScale = scale,
          .maxVisible = request.maxVisible,
          .anchor =
              PopupAnchorRect{
                  .x = static_cast<std::int32_t>(std::lround(request.pointer.x)),
                  .y = static_cast<std::int32_t>(std::lround(request.pointer.y)),
                  .width = 1,
                  .height = 1,
              },
          .parent =
              PopupSurfaceParent{
                  .attach = LayerShell::popupAttach(m_surface->layerSurface()),
                  .output = m_output,
                  .keyboardGrab = m_config.keyboard == scripting::PluginLayerKeyboard::None
                      ? wayland.extension<LayerShell>().popupKeyboardGrab(parent)
                      : PopupKeyboardGrab{},
              },
          .pointerParentSurface = parent,
          .inputSerial = request.pointer.serial,
      }
  );
}
