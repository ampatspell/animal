#include "cat_animation_queue.h"
#include "../../../base/util.h"

// An animation waiting to play.
typedef struct {
  CatAnimation animation;
  uint8_t times;
} CatAnimationQueued;

struct CatAnimationQueue {
  CatAnimationRef cat_animation; // plays the frames; owned by the queue
  CatAnimation looping;          // plays when nothing is queued
  CatAnimationQueueLoopingHandler choose_looping;
  void *context;
  uint8_t remaining; // loops the queued animation on screen still has after this one; 0 otherwise
  CatAnimationQueued queued[CAT_ANIMATION_QUEUE_MAX]; // waiting to play, first one first
  uint8_t count;
};

// Name of animation for the log (cat_frames.h).
static const char *prv_name(CatAnimation animation) {
  return (unsigned)animation < CAT_ANIMATION_COUNT ? cat_animation_names[animation] : "?";
}

// Asks choose_looping (if any) which animation to loop now.
static void prv_choose_looping(CatAnimationQueueRef queue) {
  if (!queue->choose_looping) {
    return;
  }
  CatAnimation animation = queue->choose_looping(queue->context);
  if ((unsigned)animation < CAT_ANIMATION_COUNT) {
    queue->looping = animation;
  }
}

// From the animation, at the end of each loop: plays the queued animation on screen again if it has loops left,
// otherwise the next queued one, otherwise the looping one. Switching here (cat_animation_set_animation) means the
// update that called it draws the new animation's first frame instead of the old one's again.
static void prv_did_finish_loop(CatAnimation animation, void *context) {
  CatAnimationQueueRef queue = (CatAnimationQueueRef)context;
  if (queue->remaining > 0) {
    queue->remaining--;
    return; // its first frame comes round again
  }
  if (queue->count > 0) {
    CatAnimationQueued next = queue->queued[0];
    queue->count--;
    memmove(&queue->queued[0], &queue->queued[1], queue->count * sizeof(next));
    queue->remaining = next.times - 1;
    LOG_INFO("Cat animation: %s finished, playing %s x%d (%d still queued)", prv_name(animation),
             prv_name(next.animation), next.times, queue->count);
    cat_animation_set_animation(queue->cat_animation, next.animation); // no-op if the same: it wraps to frame 0
    return;
  }
  prv_choose_looping(queue);
  if (animation != queue->looping) {
    LOG_INFO("Cat animation: %s finished, looping %s", prv_name(animation), prv_name(queue->looping));
  }
  cat_animation_set_animation(queue->cat_animation, queue->looping); // no-op if it's already looping
}

CatAnimationQueueRef cat_animation_queue_init(CatAnimationQueueOptions options) {
  GUARD_OPTIONS(options.spritesheet && (unsigned)options.animation < CAT_ANIMATION_COUNT,
                "CatAnimationQueue needs a spritesheet and an animation in range");
  ALLOC_REF(CatAnimationQueueRef, queue);
  queue->looping = options.animation;
  queue->choose_looping = options.choose_looping;
  queue->context = options.context;
  prv_choose_looping(queue);

  queue->cat_animation = cat_animation_init(CatAnimationOptions{
      .spritesheet = options.spritesheet,
      .x = options.x,
      .y = options.y,
      .animation = queue->looping,
      .did_finish_loop = prv_did_finish_loop,
      .context = queue,
  });
  GUARD_INIT(queue->cat_animation, cat_animation_queue_deinit, queue);

  return queue;
}

bool cat_animation_queue_play(CatAnimationQueueRef queue, CatAnimation animation, uint8_t times) {
  if (!queue || (unsigned)animation >= CAT_ANIMATION_COUNT || times == 0) {
    return false;
  }
  if (queue->count >= CAT_ANIMATION_QUEUE_MAX) {
    LOG_ERROR("Cat animation: queue full (%d), dropping %s x%d", CAT_ANIMATION_QUEUE_MAX, prv_name(animation), times);
    return false;
  }
  queue->queued[queue->count++] = CatAnimationQueued{.animation = animation, .times = times};
  LOG_INFO("Cat animation: queued %s x%d after %s (%d queued)", prv_name(animation), times,
           prv_name(cat_animation_get_animation(queue->cat_animation)), queue->count);
  return true;
}

void cat_animation_queue_loop(CatAnimationQueueRef queue, CatAnimation animation) {
  if (!queue || (unsigned)animation >= CAT_ANIMATION_COUNT || animation == queue->looping) {
    return;
  }
  LOG_INFO("Cat animation: looping %s instead of %s once the queue is done", prv_name(animation),
           prv_name(queue->looping));
  queue->looping = animation;
}

void cat_animation_queue_start(CatAnimationQueueRef queue) {
  if (!queue) {
    return;
  }
  cat_animation_start(queue->cat_animation);
}

void cat_animation_queue_stop(CatAnimationQueueRef queue) {
  if (!queue) {
    return;
  }
  cat_animation_stop(queue->cat_animation);
}

void cat_animation_queue_update(CatAnimationQueueRef queue) {
  if (!queue) {
    return;
  }
  cat_animation_update(queue->cat_animation);
}

void cat_animation_queue_mark_dirty(CatAnimationQueueRef queue) {
  if (!queue) {
    return;
  }
  cat_animation_mark_dirty(queue->cat_animation);
}

CatAnimation cat_animation_queue_get_animation(CatAnimationQueueRef queue) {
  if (!queue) {
    return CAT_ANIMATION_COUNT;
  }
  return cat_animation_get_animation(queue->cat_animation);
}

bool cat_animation_queue_is_playing(CatAnimationQueueRef queue) {
  return queue && cat_animation_is_playing(queue->cat_animation);
}

void cat_animation_queue_deinit(CatAnimationQueueRef queue) {
  if (!queue) {
    return;
  }
  cat_animation_deinit(queue->cat_animation);
  free(queue);
}
