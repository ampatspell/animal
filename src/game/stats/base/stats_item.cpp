#include "stats_item.h"
#include "../../../base/util.h"

#define STATS_ITEM_PADDING 6     // px around the title and the bar
#define STATS_ITEM_BAR_HEIGHT 10 // px, outline included
#define STATS_ITEM_LINE_HEIGHT 8 // px, the default 6 x 8 font at 1x

struct StatsItem {
  const char *title;
  CatPropertyRef property;
  int16_t drawn_level; // level at the last render; -1: never drawn
};

StatsItemRef stats_item_init(StatsItemOptions options) {
  GUARD_OPTIONS(options.title && options.property, "StatsItem needs a title and a property");
  ALLOC_REF(StatsItemRef, item);
  item->title = options.title;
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
  display->setTextSize(1);
  display->setTextColor(TFT_BLACK, TFT_WHITE);
  display->setTextDatum(top_left);
  display->drawString(item->title, x, frame.y + STATS_ITEM_PADDING);
  char number[4];
  snprintf(number, sizeof(number), "%d", level);
  display->setTextDatum(top_right);
  display->drawString(number, x + width, frame.y + STATS_ITEM_PADDING);

  int16_t bar_y = frame.y + STATS_ITEM_PADDING + STATS_ITEM_LINE_HEIGHT + 4;
  display->drawRect(x, bar_y, width, STATS_ITEM_BAR_HEIGHT, TFT_BLACK);
  int16_t fill = (int16_t)((width - 4) * level / CAT_PROPERTY_MAX_LEVEL);
  if (fill > 0) {
    display->fillRect(x + 2, bar_y + 2, fill, STATS_ITEM_BAR_HEIGHT - 4, TFT_BLACK);
  }
  item->drawn_level = level;
}

void stats_item_deinit(StatsItemRef item) {
  if (!item) {
    return;
  }
  free(item);
}
