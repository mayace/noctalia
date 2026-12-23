#include "ui/controls/drag_source.h"

#include "core/input/keybind_matcher.h"
#include "cursor-shape-v1-client-protocol.h"
#include "render/core/renderer.h"
#include "render/scene/input_area.h"
#include "render/scene/input_dispatcher.h"
#include "ui/controls/box.h"
#include "ui/drag_drop_controller.h"
#include "ui/palette.h"
#include "ui/style.h"

#include <algorithm>
#include <linux/input-event-codes.h>
#include <memory>
#include <utility>

// Keep pointer capture and optional whole-card interactions on the same hit area.
DragSource::DragSource(DragDropController* controller) : m_controller(controller) {
  if (m_controller != nullptr) {
    m_controller->registerSource(this);
  }
  auto area = std::make_unique<InputArea>();
  area->setAcceptedButtons(InputArea::buttonMask(BTN_LEFT));
  area->setPropagateEvents(false);
  area->setFocusable(false);
  area->setTabStop(false);
  area->setCursorShape(WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_GRAB);
  area->setOnPress([this](const InputArea::PointerData& data) {
    if (m_controller == nullptr || !m_enabled) {
      return;
    }
    if (data.button != BTN_LEFT) {
      // Secondary clicks use normal release hit-testing and never arm a drag.
      if (data.pressed && !m_dragging) {
        m_inputArea->setOnClick([this](const InputArea::PointerData& click) {
          if (!m_enabled || m_dragging) {
            return;
          }
          if (click.button == BTN_RIGHT && m_onRightClick) {
            m_onRightClick(click.sceneX, click.sceneY, click.serial, click.time);
          } else if (click.button == BTN_MIDDLE && m_onMiddleClick) {
            m_onMiddleClick();
          }
        });
      }
      return;
    }
    if (data.pressed) {
      // A left release can remove this source. Don't queue an InputArea click
      // after the controller has already handled that release.
      m_inputArea->setOnClick(nullptr);
      m_controller->arm(*this, data.localX, data.localY);
    } else {
      m_controller->release(*this, data.localX, data.localY);
    }
  });
  area->setOnEnter([this](const InputArea::PointerData&) {
    if (m_onHover && m_enabled && !m_dragging) {
      m_onHover(true);
    }
  });
  area->setOnLeave([this] {
    if (m_onHover) {
      m_onHover(false);
    }
  });
  area->setOnMotion([this](const InputArea::PointerData& data) {
    // Capture freezes hover. After release the dispatcher re-hit-tests and sends
    // motion (not enter) if the pointer is still over this same source.
    if (m_onHover && m_enabled && !m_dragging && !m_inputArea->pressed() && m_inputArea->hovered()) {
      m_onHover(true);
      return;
    }
    if (m_controller != nullptr && m_enabled) {
      m_controller->motion(*this, data.localX, data.localY);
    }
  });
  area->setOnCancel([this] {
    if (m_controller != nullptr) {
      m_controller->cancel();
    }
  });
  m_inputArea = static_cast<InputArea*>(addChild(std::move(area)));
  m_inputArea->setParticipatesInLayout(false);
  m_inputArea->setZIndex(1);
  updateInputArea();
}

void DragSource::detachController(DragDropController* controller) noexcept {
  if (m_controller == controller) {
    m_controller = nullptr;
  }
}

DragSource::~DragSource() {
  if (m_controller != nullptr) {
    m_controller->unregisterSource(this);
  }
}

void DragSource::setDragType(std::string value) {
  if (m_dragType == value) {
    return;
  }
  if (m_controller != nullptr) {
    m_controller->sourceChanged(this);
  }
  m_dragType = std::move(value);
}

void DragSource::setPayload(std::string value) {
  if (m_payload == value) {
    return;
  }
  if (m_controller != nullptr) {
    m_controller->sourceChanged(this);
  }
  m_payload = std::move(value);
}

// Disabling a source ends both its drag and any outstanding preview.
void DragSource::setEnabled(bool enabled) {
  if (m_enabled == enabled) {
    return;
  }
  if (!enabled && m_controller != nullptr) {
    m_controller->sourceChanged(this);
  }
  m_enabled = enabled;
  if (m_inputArea != nullptr) {
    m_inputArea->setEnabled(enabled);
  }
  refreshFocusRing();
  if (!enabled && m_onHover) {
    m_onHover(false);
  }
}

void DragSource::setTooltip(std::string_view text) {
  m_tooltip = text;
  applyTooltip();
}

void DragSource::applyTooltip() {
  if (m_inputArea == nullptr) {
    return;
  }
  // No tooltip while dragging: hover stays on the captured grip for the whole
  // drag, so an applied tooltip would sit next to the moving ghost.
  if (m_tooltip.empty() || m_dragging) {
    m_inputArea->clearTooltip();
  } else {
    m_inputArea->setTooltip(m_tooltip);
  }
}

void DragSource::setSourceOpacity(float opacity) {
  m_sourceOpacity = std::clamp(opacity, 0.0F, 1.0F);
  applyVisualState();
}

void DragSource::setPreviewAncestor(std::size_t levels) {
  if (m_previewAncestor == levels) {
    return;
  }
  if (m_controller != nullptr) {
    m_controller->sourceChanged(this);
  }
  m_previewAncestor = levels;
  applyVisualState();
}

void DragSource::setLiftFromLayout(bool enabled) {
  if (m_liftFromLayout == enabled) {
    return;
  }
  if (m_controller != nullptr) {
    m_controller->sourceChanged(this);
  }
  m_liftFromLayout = enabled;
}

Node* DragSource::previewTarget() noexcept {
  Node* target = this;
  for (std::size_t level = 0; level < m_previewAncestor && target->parent() != nullptr; ++level) {
    target = target->parent();
  }
  return target;
}

// Suspend hover previews as soon as the pointer crosses the drag threshold.
void DragSource::setDragging(bool dragging) {
  if (m_dragging == dragging) {
    return;
  }
  m_dragging = dragging;
  applyVisualState();
  applyTooltip();
  applyCursor();
  if (dragging && m_onHover) {
    m_onHover(false);
  }
}

void DragSource::setOnClick(std::function<void()> handler) { m_onClick = std::move(handler); }

void DragSource::fireClick() {
  if (m_onClick && m_enabled) {
    m_onClick();
  }
}

// Leave secondary buttons available to ancestors unless the card handles them.
void DragSource::updateAcceptedButtons() {
  auto mask = InputArea::buttonMask(BTN_LEFT);
  if (m_onRightClick) {
    mask |= InputArea::buttonMask(BTN_RIGHT);
  }
  if (m_onMiddleClick) {
    mask |= InputArea::buttonMask(BTN_MIDDLE);
  }
  m_inputArea->setAcceptedButtons(mask);
}

void DragSource::setOnRightClick(RightClick handler) {
  m_onRightClick = std::move(handler);
  updateAcceptedButtons();
}

void DragSource::setOnMiddleClick(std::function<void()> handler) {
  m_onMiddleClick = std::move(handler);
  updateAcceptedButtons();
}

void DragSource::setOnHover(std::function<void(bool)> handler) { m_onHover = std::move(handler); }

// Reuse the pointer area as the single tab stop and the normal button binding.
void DragSource::setFocusable(bool focusable) {
  if (m_inputArea->focusable() == focusable) {
    return;
  }
  m_inputArea->setFocusable(focusable);
  m_inputArea->setTabStop(focusable);
  if (focusable && m_focusRing == nullptr) {
    auto ring = std::make_unique<Box>();
    ring->setHitTestVisible(false);
    ring->clearFill();
    ring->setBorder(focusRingColorSpec(), Style::focusRingWidth);
    ring->setParticipatesInLayout(false);
    m_focusRing = static_cast<Box*>(m_inputArea->addChild(std::move(ring)));
    m_inputArea->setOnFocusGain([this] { refreshFocusRing(); });
    m_inputArea->setOnFocusLoss([this] { refreshFocusRing(); });
    m_inputArea->setOnKeyboardModalityChange([this] { refreshFocusRing(); });
    m_inputArea->setOnKeyDown([this](const InputArea::KeyData& key) {
      if (m_inputArea->focusable()
          && !m_inputArea->pressed()
          && !m_dragging
          && !key.preedit
          && KeybindMatcher::matches(KeybindAction::Validate, key.sym, key.modifiers)) {
        fireClick();
      }
    });
    updateInputArea();
  }
  refreshFocusRing();
}

// Overlay the card without changing its configured border or layout.
void DragSource::refreshFocusRing() {
  if (m_focusRing != nullptr) {
    m_focusRing->setVisible(
        m_enabled && m_inputArea->focusable() && m_inputArea->focused() && InputDispatcher::keyboardModality()
    );
  }
}

void DragSource::setGrabCursor(bool enabled) {
  if (m_grabCursor == enabled) {
    return;
  }
  m_grabCursor = enabled;
  applyCursor();
}

void DragSource::applyCursor() {
  if (m_inputArea == nullptr) {
    return;
  }
  m_inputArea->setCursorShape(
      m_dragging         ? WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_GRABBING
          : m_grabCursor ? WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_GRAB
                         : WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_POINTER
  );
}

void DragSource::setSize(float width, float height) {
  Flex::setSize(width, height);
  updateInputArea();
}

void DragSource::applyVisualState() {
  setOpacity(m_dragging && m_previewAncestor == 0 ? m_sourceOpacity * 0.55F : m_sourceOpacity);
}

// Keep the hit area and focus outline aligned with the card.
void DragSource::updateInputArea() {
  if (m_focusRing != nullptr) {
    m_focusRing->setFrameSize(width(), height());
  }
  if (m_inputArea != nullptr) {
    m_inputArea->setPosition(0.0F, 0.0F);
    m_inputArea->setFrameSize(width(), height());
  }
}

void DragSource::doLayout(Renderer& renderer) {
  Flex::doLayout(renderer);
  updateInputArea();
}
