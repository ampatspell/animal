#include "stats_item.h"
#include "../../../base/util.h"
#include "../../ui/progress_bar.h"

#define STATS_ITEM_PADDING 4    // px left and right of the bar
#define STATS_ITEM_TOP 3        // px above the icon
#define STATS_ITEM_GAP 4        // px between the icon and the bar
#define STATS_ITEM_BAR_HEIGHT 8 // px, outline included

struct StatsItem {
  StatsIcon icon;
  CatPropertyRef property;
  int16_t drawn_level; // level at the last render; -1: never drawn
};

StatsItemRef stats_item_init(StatsItemOptions options) {
  GUARD_OPTIONS((unsigned)options.icon < STATS_ICON_COUNT && options.property,
                "StatsItem needs an icon and a property");
  ALLOC_REF(StatsItemRef, item);
  item->icon = options.icon;
  item->property = options.property;
  item->drawn_level = -1;
  return item;
}

bool stats_item_is_stale(StatsItemRef item) {
  return item && item->drawn_level != cat_property_get_level(item->property);
}

void stats_item_render(StatsItemRef item, M5GFX *display, DeviceRect frame) {
  if (!item || !display) {
    return;
  }
  uint8_t level = cat_property_get_level(item->property);
  int16_t x = frame.x + STATS_ITEM_PADDING;
  int16_t width = frame.width - 2 * STATS_ITEM_PADDING;

  display->fillRect(frame.x, frame.y, frame.width, frame.height, TFT_WHITE);
  int16_t icon_y = frame.y + STATS_ITEM_TOP;
  stats_icon_render(item->icon, display, frame.x + (frame.width - STATS_ICON_SIZE) / 2, icon_y);

  int16_t bar_y = icon_y + STATS_ICON_SIZE + STATS_ITEM_GAP;
  progress_bar_render(display,
                      DeviceRect{.x = x, .y = bar_y, .width = (uint16_t)width, .height = STATS_ITEM_BAR_HEIGHT},
                      ProgressBarOptions{.value = level, .max = CAT_PROPERTY_MAX_LEVEL, .padding = 1});
  item->drawn_level = level;
}

void stats_item_deinit(StatsItemRef item) {
  if (!item) {
    return;
  }
  free(item);
}
