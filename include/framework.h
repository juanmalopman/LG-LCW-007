#pragma once

//
// DEPENDENCIES
//

#include <stdint.h>
#include "rtl8195a.h" /* Registers of the RTL8711AM. Realtek's SDK calls it 8195A. */

#ifdef NDEBUG
	#undef DEBUG /* Realtek also uses this name, for a pin function (hal_pinmux.h). Release builds would log to RTT without this line. */
#endif
