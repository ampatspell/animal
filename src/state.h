#pragma once

#include "device.h"

typedef struct State *StateRef; // opaque: struct is only defined in state.cpp

typedef struct {
  DeviceRef device; // must not be NULL and must outlive the state
} StateOptions;

// The pet's game state. Contents not decided yet.
// Returns NULL if device is NULL or allocation fails.
StateRef state_init(StateOptions options);

void state_deinit(StateRef state);
