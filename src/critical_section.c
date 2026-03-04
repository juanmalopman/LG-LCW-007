
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Includes.

#include "framework.h"

// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Enters critical section before executing critical code.

void enterCritical()
{
	// ==============================================================================================
	// Enter critical section.
	// ==============================================================================================

	// ==============================================================================================
	// 10.4.3.12 Priority Mask Register
	// ==============================================================================================
	// 0: no effect
	// 1: prevents the activation of all exceptions with configurable priority.
	// Set primask. CPSID I ;Change Processor State/Disable Interrupts (sets PRIMASK = 1).
	__asm__ volatile ("CPSID I" : : : "memory");

	// Memory barrier
	// ISB acts as an instruction synchronization barrier. It flushes the pipeline of the processor, so that all instructions following the ISB are fetched from memory again, after the ISB instruction has been completed.
	// DMB acts as a data memory barrier. It ensures that all explicit memory accesses that appear, in program order, before the DMB instruction are completed before any explicit memory accesses that appear, in program order, after the DMB instruction. DMB does not affect the ordering or execution of instructions that do not access memory.
	do
	{\
		__asm__ volatile ("isb 0xF":::"memory");
		__asm__ volatile ("dmb 0xF":::"memory");
		__asm__ volatile ("isb 0xF":::"memory");
	} while (0U);
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Leaves critical section after executing critical code.

void leaveCritical()
{
	// ==============================================================================================
	// Leave critical section.
	// ==============================================================================================

	// Memory barrier
	// ISB acts as an instruction synchronization barrier. It flushes the pipeline of the processor, so that all instructions following the ISB are fetched from memory again, after the ISB instruction has been completed.
	// DMB acts as a data memory barrier. It ensures that all explicit memory accesses that appear, in program order, before the DMB instruction are completed before any explicit memory accesses that appear, in program order, after the DMB instruction. DMB does not affect the ordering or execution of instructions that do not access memory.
	do
	{\
		__asm__ volatile ("isb 0xF":::"memory");
		__asm__ volatile ("dmb 0xF":::"memory");
		__asm__ volatile ("isb 0xF":::"memory");
	} while (0U);

	// ==============================================================================================
	// 10.4.3.12 Priority Mask Register
	// ==============================================================================================
	// 0: no effect
	// 1: prevents the activation of all exceptions with configurable priority.
	// Set primask. CPSIE I ;Change Processor State/Enable Interrupts (sets PRIMASK = 0).
	__asm__ volatile ("CPSIE I" : : : "memory");
}

