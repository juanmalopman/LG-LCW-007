
//
// DEPENDENCIES
//

#include "framework.h"
#include "critical_section.h"
#include "rtt.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint32_t buffer_up_size = 4096U;
constexpr uint32_t num_buffers_up = 1U;
constexpr uint32_t num_buffers_down = 1U; /* Segger RTT Viewer expects at least one. */
constexpr uint8_t  id_length_segger = 16U; /* Segger RTT Viewer expects 16 bytes with the SEGGER RTT string sequence. */

//
// STRUCTS
//

// Description for a circular buffer.
typedef struct
{
  const     char*     name;         /* Optional name: "Terminal", "SysView", "J-Scope_t4i4" */
            char*     buffer_ptr;   /* Pointer to start of buffer */
            uint32_t  buffer_size;  /* Buffer size in bytes. */
            uint32_t  write_offset; /* Position of next item to be written. */
  volatile  uint32_t  read_offset;  /* Position of next item to be read by host. Must be volatile since it may be modified by host. */
            uint32_t  flags;        /* Configuration flags. */
} b_rtt_descriptor_t;


// RTT control block. Describes the number of buffers available and their configuration.
typedef struct
{
  char                buffer_cfg_id[id_length_segger];    // Needs initializing to "SEGGER RTT".
  int32_t             num_buffers_up_cfg;
  int32_t             num_buffers_down_cfg;
  b_rtt_descriptor_t buffer_up_desc[num_buffers_up];      // Up buffers, transferring information up from target via debug probe to host.
  b_rtt_descriptor_t buffer_down_desc[num_buffers_down];  // Down buffers, transferring information down from host via debug probe to target.
} rtt_cfg_t;

//
// GLOBAL VARIABLES
//

__attribute__((section(".rtt_control_block"), used)) // Guarantee 0x1006F000 address always thanks to linker script.
rtt_cfg_t buffers_cfg = { 0 };
alignas(4)
static char buffer_up[buffer_up_size];

//
// FUNCTIONS
//

void rtt_setup(void)
{

  critical_section_enter();

  buffers_cfg.num_buffers_up_cfg              = 1;
  buffers_cfg.num_buffers_down_cfg            = 0;
  buffers_cfg.buffer_up_desc[0].name          = "Terminal";
  buffers_cfg.buffer_up_desc[0].buffer_ptr    = buffer_up;
  buffers_cfg.buffer_up_desc[0].buffer_size   = buffer_up_size;
  buffers_cfg.buffer_up_desc[0].write_offset  = 0U;
  buffers_cfg.buffer_up_desc[0].read_offset   = 0U;
  buffers_cfg.buffer_up_desc[0].flags         = 0U;


   static const char init_str[] = "\0\0\0\0\0\0TTR REGGES";
  for (uint8_t i = 0; i < sizeof(init_str) - 1 && i < sizeof(buffers_cfg.buffer_cfg_id); ++i)
  {
    buffers_cfg.buffer_cfg_id[i] = init_str[sizeof(init_str) - 2 - i];  // Skip terminating \0.
  }

  critical_section_leave();

  rtt_console(  "\n"
                "\n"
                "--------------------------\n"
                "Juan Manuel Lopez Manzano\n"
                "LG-LCW-007-Bridge (v1)\n"
                "Dec 2026\n"
                "--------------------------\n" );
}

// Writes the circular buffer. If full, overwrites data.
static void internal_write_circular_buffer(const char* s, uint32_t len)
{
  critical_section_enter(); // Several tasks write here.

  for (uint32_t i = 0; i < len; ++i)
  {
    buffer_up[buffers_cfg.buffer_up_desc[0].write_offset] = s[i];
    buffers_cfg.buffer_up_desc[0].write_offset++;
    if (buffers_cfg.buffer_up_desc[0].write_offset == buffer_up_size)
    {
      buffers_cfg.buffer_up_desc[0].write_offset = 0;
    }
    if (buffers_cfg.buffer_up_desc[0].write_offset == buffers_cfg.buffer_up_desc[0].read_offset)
    {
      buffers_cfg.buffer_up_desc[0].read_offset++;
      // Wrap around if we hit the end
      if (buffers_cfg.buffer_up_desc[0].read_offset == buffer_up_size)
      {
          buffers_cfg.buffer_up_desc[0].read_offset = 0;
      }
    }
  }

  critical_section_leave();
}

void rtt_console(const char* s)
{
  #ifdef DEBUG
  
  if (s != nullptr) /* Prevent crash on nullptr. */
  {
    // Calculate the length of the string
    uint32_t len = 0;
    for (; s[len] != 0; len++) { /* Nothing */ }

    if (len != 0) /* Prevent crash on 0 len. */
    {
      internal_write_circular_buffer(s, len);
    }
  }
  
  #else
    (void)s; /* Acknowledge unused parameter to suppress warnings */
  #endif
}

void rtt_console_number(uint32_t number)
{
  #ifdef DEBUG
  char temp_buf[11];
  int pos = 0;
  if (number == 0)
  {
    temp_buf[pos++] = '0';
  }
  else
  {
      while (number > 0)
      {
          temp_buf[pos++] = '0' + (number % 10);
          number /= 10;
      }
      // Reverse digits
      for (int k = 0; k < pos / 2; k++)
      {
          char t = temp_buf[k];
          temp_buf[k] = temp_buf[pos - 1 - k];
          temp_buf[pos - 1 - k] = t;
      }
  }
  temp_buf[pos] = '\0';
  rtt_console(temp_buf);
  #endif
}

void rtt_console_hex(const uint8_t* bytes, uint16_t length)
{ 
  char hex_dump[4] = {};
  
  // A lookup table for converting a 4-bit value to its hex character.
  const char hex_chars[] = "0123456789ABCDEF";

  for (int i = 0; i < length; i++)
  {
    uint8_t destPos = 0;
    if (i) {hex_dump[0] = ' '; destPos++;}
    // Convert the high and low 4 bits (nibbles) to hex characters.
    hex_dump[destPos] = hex_chars[(bytes[i] >> 4) & 0x0F];
    hex_dump[destPos + 1] = hex_chars[bytes[i] & 0x0F];
    rtt_console(hex_dump);
  }
}


