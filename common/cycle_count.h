//---------------------------------------------------------------------------

#pragma once
#include <stdint.h>

//---------------------------------------------------------------------------

#if JAVELIN_PLATFORM_NRF5_SDK

class CycleCount {
public:
  static void Enable() {
    *demcr |= 0x01000000;
    dwt->ctrl |= 1;
  }

  static void Disable() {
    dwt->ctrl &= ~1;
    *demcr &= ~0x01000000;
  }

  static uint32_t Read() { return dwt->cyccnt; }

  static uint32_t Delta(uint32_t start, uint32_t end) { return end - start; }

private:
  struct Dwt {
    volatile uint32_t ctrl;
    volatile uint32_t cyccnt;
  };

  static inline volatile uint32_t *const demcr = (uint32_t *)0xE000EDFC;
  static inline Dwt *const dwt = (Dwt *)0xE0001000;
};

#elif JAVELIN_CPU_HAZARD_3 || defined(__riscv)

class CycleCount {
public:
  static void Enable() { asm volatile("csrci mcountinhibit, 1"); }

  static void Disable() { asm volatile("csrsi mcountinhibit, 1"); }

  static uint32_t Read() {
    uint32_t value;
    asm volatile("csrr %0, mcycle" : "=r"(value));
    return value;
  }

  static uint32_t Delta(uint32_t start, uint32_t end) { return end - start; }
};

#elif JAVELIN_CPU_CORTEX_M0 || JAVELIN_CPU_CORTEX_M4 ||                        \
    JAVELIN_CPU_CORTEX_M33 || defined(__arm__)

class CycleCount {
public:
  static void Enable() {
    sysTick->csr |= 5;
    sysTick->rvr = 0xffffff;
  }

  static void Disable() { sysTick->csr &= ~1; }

  static uint32_t Read() { return -sysTick->cvr; }

  static uint32_t Delta(uint32_t start, uint32_t end) {
    return (end - start) & 0xffffff;
  }

private:
  struct SysTick {
    volatile uint32_t csr;
    volatile uint32_t rvr;
    volatile uint32_t cvr;
    volatile uint32_t calib;
  };

  static inline SysTick *const sysTick = (SysTick *)0xE000E010;
};

#else
#error Unsupported CPU architecture
#endif

//---------------------------------------------------------------------------

class CycleCountSentry {
public:
  CycleCountSentry() { CycleCount::Enable(); }
  ~CycleCountSentry() { CycleCount::Disable(); }
};

//---------------------------------------------------------------------------
