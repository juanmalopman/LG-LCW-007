#pragma once

//
// GLOBAL VARIABLES
//

extern uint32_t start_data_ram, end_data_ram, start_data_flash;
extern uint32_t  start_bss_ram, end_bss_ram;
extern uint32_t end_stack;

//
// FUNCTIONS
//

void system_init_mcu(void);




