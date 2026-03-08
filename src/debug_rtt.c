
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
// Global variables.

// 1. Force this struct into the .rtt_control_block section defined in linker script so that the buffer gets the 0x20000000 address always
__attribute__((section(".rtt_control_block"), used))
volatile RTT_BUFFERS_CONFIG buffersConfig = {0};
__attribute__((aligned(4)))
static char upBuffer [MY_DEBUG_RTT_BUFFER_SIZE];


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Functions.

// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupRTT().

void setupRTT()
{
  critical_section_enter();

  buffersConfig.MaxNumUpBuffers           = 1;
  buffersConfig.MaxNumDownBuffers         = 0;
  buffersConfig.aUp[0].sName              = "Terminal";
  buffersConfig.aUp[0].pBuffer            = upBuffer;
  buffersConfig.aUp[0].SizeOfBuffer       = MY_DEBUG_RTT_BUFFER_SIZE;
  buffersConfig.aUp[0].hostReadOffset     = 0u;
  buffersConfig.aUp[0].bufferWriteOffset  = 0u;
  buffersConfig.aUp[0].Flags              = 0;

  // Copy Id string backwards for J-Link to "find" the control block in RAM and not where the "\0\0\0\0\0\0TTR REGGES" literal is in flash.
  static const char initString[] = "\0\0\0\0\0\0TTR REGGES";
  for (uint8_t i = 0; i < sizeof(initString) - 1; ++i)
  {
    buffersConfig.acID[i] = initString[sizeof(initString) - 2 - i];  // Skip terminating \0 at the end of the array
  }

  critical_section_leave();

  console(  "\n"
            "--------------------------\n"
            "Juan Manuel Lopez Manzano\n"
            "I2C-Lights-Controller (v3)\n"
            "Feb 2026\n"
            "--------------------------\n" );
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void writeCircularBuffer().

// Writes a 1024 bytes up circular buffer. If full, overwrites data.
void writeCircularBuffer(const char* s, uint32_t len)
{
  for (uint32_t i = 0; i < len; ++i)
  {
    upBuffer[buffersConfig.aUp[0].bufferWriteOffset] = s[i];
    buffersConfig.aUp[0].bufferWriteOffset++;
    if (buffersConfig.aUp[0].bufferWriteOffset == MY_DEBUG_RTT_BUFFER_SIZE)
    {
      buffersConfig.aUp[0].bufferWriteOffset = 0;
    }
    if (buffersConfig.aUp[0].bufferWriteOffset == buffersConfig.aUp[0].hostReadOffset)
    {
      buffersConfig.aUp[0].hostReadOffset++;
      // Wrap around if we hit the end
      if (buffersConfig.aUp[0].hostReadOffset == MY_DEBUG_RTT_BUFFER_SIZE) {
          buffersConfig.aUp[0].hostReadOffset = 0;
      }
    }
  }
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void console().

// Your custom function to send messages to the JLink console
void console(const char* s)
{
  #ifndef CONSOLE_DISABLED
  // Prevent crashing on NULL pointer
  if (s == nullptr) { return; }

  // Calculate the length of the string
  uint32_t len = 0;
  for (; s[len]; len++) { /* Nothing */ }

  // Write the entire string in a single call if it has content
  if (!len) { return; }

  writeCircularBuffer(s,len);
  
  #endif
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void consoleNum().

void consoleNum(uint32_t number)
{
  #ifndef CONSOLE_DISABLED
  char temp_buf[11];
  int pos = 0;
  if (number == 0) temp_buf[pos++] = '0';
  else {
      while (number > 0) {
          temp_buf[pos++] = '0' + (number % 10);
          number /= 10;
      }
      // Reverse digits
      for (int k = 0; k < pos / 2; k++) {
          char t = temp_buf[k];
          temp_buf[k] = temp_buf[pos - 1 - k];
          temp_buf[pos - 1 - k] = t;
      }
  }
  temp_buf[pos] = '\0';
  console(temp_buf);
  #endif
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void consoleHex(char* bytes).


void consoleHex(char* bytes, uint16_t length)
{ 
  char consoleString[4] = {};
  
  // A lookup table for converting a 4-bit value to its hex character.
  const char hex_chars[] = "0123456789ABCDEF";

  for (int i = 0; i < length; i++)
  {
    uint8_t destPos = 0;
    if (i) {consoleString[0] = ' '; destPos++;}
    // Convert the high and low 4 bits (nibbles) to hex characters.
    consoleString[destPos] = hex_chars[(bytes[i] >> 4) & 0x0F];
    consoleString[destPos + 1] = hex_chars[bytes[i] & 0x0F];
    console(consoleString);
  }
}


