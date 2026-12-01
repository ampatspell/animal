#include "stats_layer.h"
#include "../../base/util.h"

#define STATS_LAYER_HEIGHT 36 // px

struct StatsLayer {
  DeviceRef device;
  DeviceRect frame;
  bool needs_render; // not on screen yet: the next update draws it
};

static void prv_render(StatsLayerRef stats_layer) {
  M5GFX *display = device_get_display(stats_layer->device);
  DeviceRect frame = stats_layer->frame;
  display->startWrite();
  display->setClipRect(frame.x, frame.y, frame.width, frame.height);
  display->fillRect(frame.x, frame.y, frame.width, frame.height, TFT_WHITE);
  display->setTextColor(TFT_BLACK, TFT_WHITE);
  display->setTextDatum(middle_center);
  display->drawString("stats", frame.x + frame.width / 2, frame.y + frame.height / 2);
  display->drawFastHLine(frame.x, frame.y + frame.height - 1, frame.width, TFT_BLACK);
  display->clearClipRect();
  display->endWrite(); // refreshes the panel
}

StatsLayerRef stats_layer_init(StatsLayerOptions options) {
  GUARD_OPTIONS(options.device, "StatsLayer needs a device");
  ALLOC_REF(StatsLayerRef, stats_layer);
  stats_layer->device = options.device;
  DeviceSize display = device_get_display_size(options.device);
  stats_layer->frame = DeviceRect{.x = 0, .y = 0, .width = display.width, .height = STATS_LAYER_HEIGHT};
  stats_layer->needs_render = true;
  return stats_layer;
}

DeviceRect stats_layer_get_frame(StatsLayerRef stats_layer) {
  if (!stats_layer) {
    return DeviceRect{};
  }
  return stats_layer->frame;
}

void stats_layer_update(StatsLayerRef stats_layer) {
  if (!stats_layer || !stats_layer->needs_render) {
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
  free(stats_layer);
}
