#include "stats.h"
#include "../../base/util.h"
#include "base/stats_layer.h"

#define STATS_HEIGHT 36 // px, the strip across the top of the display

struct Stats {
  StatsLayerRef stats_layer; // owned by the stats
};

StatsRef stats_init(StatsOptions options) {
  GUARD_OPTIONS(options.device, "Stats needs a device");
  ALLOC_REF(StatsRef, stats);

  DeviceSize display = device_get_display_size(options.device);
  stats->stats_layer = stats_layer_init(StatsLayerOptions{
      .device = options.device,
      .frame = DeviceRect{.x = 0, .y = 0, .width = display.width, .height = STATS_HEIGHT},
  });
  GUARD_INIT(stats->stats_layer, stats_deinit, stats);

  return stats;
}

bool stats_add_property(StatsRef stats, const char *title, CatPropertyRef property) {
  if (!stats) {
    return false;
  }
  StatsItemRef item = stats_item_init(StatsItemOptions{.title = title, .property = property});
  return item && stats_layer_add_item(stats->stats_layer, item);
}

uint16_t stats_get_height(StatsRef stats) {
  if (!stats) {
    return 0;
  }
  return stats_layer_get_frame(stats->stats_layer).height;
}

void stats_update(StatsRef stats) {
  if (!stats) {
    return;
  }
}

void stats_draw(StatsRef stats) {
  if (!stats) {
    return;
  }
  stats_layer_draw(stats->stats_layer);
}

void stats_mark_dirty(StatsRef stats) {
  if (!stats) {
    return;
  }
  stats_layer_mark_dirty(stats->stats_layer);
}

void stats_device_did_woke_up(StatsRef stats, DeviceWake wake) {
  if (!stats) {
    return;
  }
  stats_layer_did_woke_up(stats->stats_layer, wake);
}

void stats_device_will_go_to_sleep(StatsRef stats, RunloopSleep reason) {
  if (!stats) {
    return;
  }
  stats_layer_will_go_to_sleep(stats->stats_layer, reason);
}

void stats_deinit(StatsRef stats) {
  if (!stats) {
    return;
  }
  stats_layer_deinit(stats->stats_layer);
  free(stats);
}
