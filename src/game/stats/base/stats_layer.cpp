#include "stats_layer.h"
#include "../../../base/util.h"

struct StatsLayer {
  DeviceRef device;
  DeviceRect frame;
  StatsItemRef items[STATS_LAYER_MAX_ITEMS]; // owned by the layer; the first item_count are set
  uint8_t item_count;
  bool needs_render; // not on screen yet: the next draw draws it
};

// Item index's share of the layer, above the bottom line.
static DeviceRect prv_item_frame(StatsLayerRef stats_layer, uint8_t index) {
  DeviceRect frame = stats_layer->frame;
  uint16_t width = frame.width / stats_layer->item_count;
  return DeviceRect{
      .x = (int16_t)(frame.x + index * width),
      .y = frame.y,
      .width = width,
      .height = (uint16_t)(frame.height - 1),
  };
}

static bool prv_is_stale(StatsLayerRef stats_layer) {
  for (uint8_t i = 0; i < stats_layer->item_count; i++) {
    if (stats_item_is_stale(stats_layer->items[i])) {
      return true;
    }
  }
  return false;
}

static void prv_render(StatsLayerRef stats_layer) {
  M5GFX *display = device_get_display(stats_layer->device);
  DeviceRect frame = stats_layer->frame;
  display->startWrite();
  display->setClipRect(frame.x, frame.y, frame.width, frame.height);
  display->fillRect(frame.x, frame.y, frame.width, frame.height, TFT_WHITE);
  for (uint8_t i = 0; i < stats_layer->item_count; i++) {
    stats_item_render(stats_layer->items[i], display, prv_item_frame(stats_layer, i));
  }
  display->drawFastHLine(frame.x, frame.y + frame.height - 1, frame.width, TFT_BLACK);
  display->clearClipRect();
  display->endWrite(); // refreshes the panel
}

StatsLayerRef stats_layer_init(StatsLayerOptions options) {
  GUARD_OPTIONS(options.device && options.frame.width && options.frame.height, "StatsLayer needs a device and a frame");
  ALLOC_REF(StatsLayerRef, stats_layer);
  stats_layer->device = options.device;
  stats_layer->frame = options.frame;
  stats_layer->needs_render = true;
  return stats_layer;
}

DeviceRect stats_layer_get_frame(StatsLayerRef stats_layer) {
  if (!stats_layer) {
    return DeviceRect{};
  }
  return stats_layer->frame;
}

bool stats_layer_add_item(StatsLayerRef stats_layer, StatsItemRef item) {
  if (!stats_layer || !item) {
    stats_item_deinit(item);
    return false;
  }
  if (stats_layer->item_count >= STATS_LAYER_MAX_ITEMS) {
    LOG_ERROR("StatsLayer is full (%d items)", STATS_LAYER_MAX_ITEMS);
    stats_item_deinit(item);
    return false;
  }
  stats_layer->items[stats_layer->item_count++] = item;
  stats_layer->needs_render = true; // the others get narrower
  return true;
}

void stats_layer_draw(StatsLayerRef stats_layer) {
  if (!stats_layer || !(stats_layer->needs_render || prv_is_stale(stats_layer))) {
    return;
  }
  prv_render(stats_layer);
  stats_layer->needs_render = false;
}

void stats_layer_mark_dirty(StatsLayerRef stats_layer) {
  if (!stats_layer) {
    return;
  }
  stats_layer->needs_render = true;
}

void stats_layer_did_woke_up(StatsLayerRef stats_layer, DeviceWake wake) {
  if (!stats_layer) {
    return;
  }
}

void stats_layer_will_go_to_sleep(StatsLayerRef stats_layer, RunloopSleep reason) {
  if (!stats_layer) {
    return;
  }
}

void stats_layer_deinit(StatsLayerRef stats_layer) {
  if (!stats_layer) {
    return;
  }
  for (uint8_t i = 0; i < stats_layer->item_count; i++) {
    stats_item_deinit(stats_layer->items[i]);
  }
  free(stats_layer);
}
