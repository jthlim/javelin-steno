//---------------------------------------------------------------------------

#include "task_queue.h"
#include "javelin/console.h"

//---------------------------------------------------------------------------

TaskQueue TaskQueue::instance;

//---------------------------------------------------------------------------

[[gnu::weak]] void TaskQueue::AddInternal(void (*fn)(void *), void *context) {
  AddNoWakeInternal(fn, context);
}

void TaskQueue::AddNoWakeInternal(void (*fn)(void *), void *context) {
  const uint32_t i = __atomic_fetch_add(&end, 1, __ATOMIC_RELAXED);
  queue[i & (QUEUE_SIZE - 1)].Set(fn, context);
}

void TaskQueue::RunAllInternal() {
  uint32_t i = start;
  while (i != end) {
    queue[i & (QUEUE_SIZE - 1)].Run();
    ++i;
  }
  start = i;
}

//---------------------------------------------------------------------------

void TaskQueue::PrintInfo() {
  TaskQueue localCopy = instance;
  Console::Printf("Task Queue Start: %zu, End: %zu\n", localCopy.start,
                  localCopy.end);
  for (size_t i = 0; i < QUEUE_SIZE; ++i) {
    Console::Printf("[%zu]: %p\n", i, localCopy.queue[i].fn);
  }
}

//---------------------------------------------------------------------------
