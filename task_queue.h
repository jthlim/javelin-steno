//---------------------------------------------------------------------------

#pragma once
#include <stddef.h>
#include <stdint.h>

//---------------------------------------------------------------------------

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

  uint32_t start;
  volatile uint32_t end;
  TaskEntry queue[QUEUE_SIZE];

  static TaskQueue instance;
};

//---------------------------------------------------------------------------
