//---------------------------------------------------------------------------

#pragma once
#include <stddef.h>

//---------------------------------------------------------------------------

// TaskQueue::RunAll is always called in the main thread, but can have
// functions queued from interrupts or the main thread.
//
// To do this safely, adding an element always increments the end atomically,
// then the fn and context are written after.
//
// Queueing more than QUEUE_SIZE is unsupported.
class TaskQueue {
public:
  static void Add(void (*fn)(void *), void *context = nullptr) {
    instance.AddInternal(fn, context);
  }
  static void AddNoWake(void (*fn)(void *), void *context = nullptr) {
    instance.AddNoWakeInternal(fn, context);
  }

  static void RunAll() { instance.RunAllInternal(); }

  static void PrintInfo();

private:
  static const size_t QUEUE_SIZE = 8;

  void AddInternal(void (*fn)(void *), void *context);
  void AddNoWakeInternal(void (*fn)(void *), void *context);
  void RunAllInternal();

  struct TaskEntry {
    void (*fn)(void *);
    void *context;

    void Set(void (*aFn)(void *), void *aContext) {
      fn = aFn;
      context = aContext;
    }

    void Run() const { (*fn)(context); }
  };

  volatile size_t start;
  volatile size_t end;
  TaskEntry queue[QUEUE_SIZE];

  static TaskQueue instance;
};

//---------------------------------------------------------------------------
