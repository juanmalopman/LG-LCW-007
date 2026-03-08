
//
// DEPENDENCIES
//

#include "framework.h"

//
// FUNCTIONS
//


void critical_section_enter(void)
{
	// Disable interrupts (Sets PRIMASK = 1). The "memory" clobber acts as a compiler fence.
	__asm__ volatile ("CPSID I" : : : "memory");

	// Memory barrier: Ensure no code inside the critical section gets executed/reordered before the interrupt disable instruction has fully taken effect.
	// Instruction Synchronization Barrier: Flushes the pipeline of the processor, so that all instructions following the ISB are fetched from memory again.
	// Data Memory Barrier: Ensures that all explicit memory accesses before it are completed before any other explicit memory accesses after it.
	__asm__ volatile ("isb 0xF":::"memory");
	__asm__ volatile ("dmb 0xF":::"memory");
	__asm__ volatile ("isb 0xF":::"memory");

}

void critical_section_exit(void)
{
	// Memory barrier: Ensure all memory writes from inside the critical section are fully committed to memory before interrupts are re-enabled.
	// Instruction Synchronization Barrier: Flushes the pipeline of the processor, so that all instructions following the ISB are fetched from memory again.
	// Data Memory Barrier: Ensures that all explicit memory accesses before it are completed before any other explicit memory accesses after it.
	__asm__ volatile ("isb 0xF":::"memory");
	__asm__ volatile ("dmb 0xF":::"memory");
	__asm__ volatile ("isb 0xF":::"memory");

	// Re-enable interrupts (Sets PRIMASK = 0). The "memory" clobber acts as a compiler fence.
	__asm__ volatile ("CPSIE I" : : : "memory");
}

