//---------------------------------------------------------------------------

#include "task_queue.h"
#include "console.h"

//---------------------------------------------------------------------------

TaskQueue TaskQueue::instance;

//---------------------------------------------------------------------------

[[gnu::weak]] void TaskQueue::AddInternal(void (*fn)(void *), void *context) {
  AddNoWakeInternal(fn, context);
}

void TaskQueue::AddNoWakeInternal(void (*fn)(void *), void *context) {
  const size_t i = __atomic_fetch_add(&end, 1, __ATOMIC_RELAXED);
  queue[i & (QUEUE_SIZE - 1)].Set(fn, context);
}

void TaskQueue::RunAllInternal() {
  while (start != end) {
    const size_t index = start;
    const TaskEntry entry = queue[index & (QUEUE_SIZE - 1)];
    asm volatile("" ::: "memory");
    start = index + 1;
    entry.Run();
  }
}

//---------------------------------------------------------------------------

void TaskQueue::PrintInfo() {
  TaskQueue localCopy = instance;
  Console::Printf("Task Queue Start: 0x%zx, End: 0x%zx\n", localCopy.start,
                  localCopy.end);
  for (size_t i = 0; i < QUEUE_SIZE; ++i) {
    Console::Printf("[%zu]: %p\n", i, localCopy.queue[i].fn);
  }
}

//---------------------------------------------------------------------------
