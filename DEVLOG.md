# Keebdeck Dev Log

## 2026-05-30 — Stop1 sleep spurious wakeup fix

**Symptom:** After the idle timeout the PPK2 showed a brief current dip then returned to normal running consumption. Serial showed `Sleeping...\r\nW\r\n` with no key pressed.

**Diagnosis:**
1. `W` (not `B`) confirmed the MCU was resuming from Stop1, not resetting.
2. Wakeup was immediate and unprompted — no switch pressed.
3. Clearing the EXTI pending flag (`__HAL_GPIO_EXTI_CLEAR_IT`) alone did not help.
4. Clearing the NVIC pending latch (`NVIC_ClearPendingIRQ(EXTI0_1_IRQn)`) also did not help.

**Root cause:** SysTick fires every 1 ms. On Cortex-M0+, if any enabled interrupt is pending when `WFI` executes, the processor returns immediately without entering deep sleep — it never actually enters Stop1. The HAL's `HAL_PWREx_EnterSTOP1Mode` does not suspend SysTick internally, so there is a race every millisecond.

**Fix:** Suspend SysTick before entering Stop1 and resume it after waking:

```c
HAL_SuspendTick();
HAL_PWREx_EnterSTOP1Mode(PWR_STOPENTRY_WFI);
SystemClock_Config();   /* restore HSI 16 MHz after stop */
HAL_ResumeTick();
```

Also flush the EXTI and NVIC pending bits beforehand to discard any glitch from the rows switching HIGH:

```c
HAL_Delay(10);                          /* let row-HIGH transients settle */
wakeup_edge = 0;
__HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_0);
NVIC_ClearPendingIRQ(EXTI0_1_IRQn);
HAL_SuspendTick();
HAL_PWREx_EnterSTOP1Mode(PWR_STOPENTRY_WFI);
```

**Result:** MCU now stays in Stop1 until a real keypress pulls PA0 high through the BAT54C wakeup diodes.
