
//
// DEPENDENCIES
//

#include "framework.h"

//
// LOCAL VARIABLES
//

static uint32_t open_sections = 0; /* How many critical sections are open, one inside the other. */
static uint32_t previous_primask = 0; /* Interrupt state before the first one: 0 = enabled, 1 = disabled. */

//
// FUNCTIONS
//

void critical_section_enter(void)
{
	uint32_t primask;

	// Remember if interrupts were already disabled.
	__asm__ volatile ("MRS %0, PRIMASK" : "=r" (primask) : : "memory");

	// Disable interrupts (Sets PRIMASK = 1). The "memory" clobber acts as a compiler fence.
	__asm__ volatile ("CPSID I" : : : "memory");

	// Memory barrier: Ensure no code inside the critical section gets executed/reordered before the interrupt disable instruction has fully taken effect.
	// Instruction Synchronization Barrier: Flushes the pipeline of the processor, so that all instructions following the ISB are fetched from memory again.
	// Data Memory Barrier: Ensures that all explicit memory accesses before it are completed before any other explicit memory accesses after it.
	__asm__ volatile ("isb 0xF":::"memory");
	__asm__ volatile ("dmb 0xF":::"memory");
	__asm__ volatile ("isb 0xF":::"memory");

	// From here on nothing can interrupt, so both variables are safe to use.
	if (open_sections == 0) { previous_primask = primask; }
	open_sections++;
}

void critical_section_leave(void)
{
	open_sections--;
	if (open_sections != 0) { return; } /* Still inside another critical section. */

	uint32_t primask = previous_primask;

	// Memory barrier: Ensure all memory writes from inside the critical section are fully committed to memory before interrupts are re-enabled.
	// Instruction Synchronization Barrier: Flushes the pipeline of the processor, so that all instructions following the ISB are fetched from memory again.
	// Data Memory Barrier: Ensures that all explicit memory accesses before it are completed before any other explicit memory accesses after it.
	__asm__ volatile ("isb 0xF":::"memory");
	__asm__ volatile ("dmb 0xF":::"memory");
	__asm__ volatile ("isb 0xF":::"memory");

	// Put interrupts back as they were (Sets PRIMASK = 0 if they were enabled). The "memory" clobber acts as a compiler fence.
	__asm__ volatile ("MSR PRIMASK, %0" : : "r" (primask) : "memory");
}
