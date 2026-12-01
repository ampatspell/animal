#include "cat_state.h"
#include "../../base/util.h"

struct CatState {
  uint8_t unused; // nothing yet; a struct needs a member
};

CatStateRef cat_state_init(void) {
  ALLOC_REF(CatStateRef, cat_state);
  return cat_state;
}

void cat_state_update(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
}

void cat_state_device_did_woke_up(CatStateRef cat_state, DeviceWake wake) {
  if (!cat_state) {
    return;
  }
}

void cat_state_device_will_go_to_sleep(CatStateRef cat_state, RunloopSleep reason) {
  if (!cat_state) {
    return;
  }
}

void cat_state_deinit(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  free(cat_state);
}
