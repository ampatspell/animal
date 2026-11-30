#include "state.h"
#include "util.h"

struct State {
  DeviceRef device;
};

StateRef state_init(StateOptions options) {
  if (!options.device) {
    LOG_ERROR("State needs a device");
    return NULL;
  }

  StateRef state = (StateRef)malloc(sizeof(struct State));
  GUARD_NOT_NULL(state, "Failed to allocate State");
  memset(state, 0, sizeof(struct State));
  state->device = options.device;

  return state;
}

void state_deinit(StateRef state) {
  if (!state) {
    return;
  }
  free(state);
}
