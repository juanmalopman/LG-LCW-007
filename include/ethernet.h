#pragma once

//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-
//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
// Defines.


#define TX_BUFFER_SIZE 512  // Max Ethernet frame size TX
#define RX_BUFFER_SIZE_WISH 4000 // Max Ethernet frame size RX. With jumbo frames enabled, 1518 bytes is NOT the max frame length.
#define RX_BUFFER_QUANTITY 4 // Min 2 Rx buffers


// GMAC gets configured with 64 byte multiples. Here's some pre-processor work to assure that.
#define ALIGNMENT_MULTIPLE 64
#define ALIGN_UP(N, A)     (((N) + (A) - 1) & ~((A) - 1))
#define RX_BUFFER_SIZE     ALIGN_UP(RX_BUFFER_SIZE_WISH, ALIGNMENT_MULTIPLE)

//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-
//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
// Structs.

typedef struct
{
    uint32_t address; // Buffer address + ownership bit
    uint32_t status;  // Status and length
    uint32_t dummyAddress; // DMA accesses 64 bit chunks
    uint32_t dummyStatus;
} txDescriptorGMAC;

typedef struct
{
    uint32_t address; // 31:2 - Address of beginning of buffer
                      // 1    - Wrap—marks last descriptor in receive buffer descriptor list.
                      // 0    - Ownership—needs to be zero for the GMAC to write data to the receive buffer. GMAC sets to one once when a frame is written.

    uint32_t status;  // Status and length. See "Table 24-2. Receive Buffer Descriptor Entry" for more bits and their function.
                      // 15   - End of frame — when set by GMAC, the buffer contains the end of a received frame.
                      // 14   - Start of frame — when set by GMAC, the buffer contains the start of a received frame.
                      // 12:0 - Length of the received frame.
} rxDescriptorGMAC;


//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-
//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
// Extern global variables declarations.

extern uint8_t ipHasBeenBroadcasted;
extern volatile uint16_t lamp_red; // LEDs have 8 bit PWM but are separated in 2 circuits for each channel
extern volatile uint16_t lamp_green;
extern volatile uint16_t lamp_blue;
extern volatile uint16_t lamp_white;
extern volatile bool i2c_lights_update_pending;
extern volatile bool specialRequestGET;

//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-
//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
// Functions.

void setupGMAC();
void setupPinsGMAC();
void setupConfGMAC();
void checkLinkGMAC();
uint8_t broadcastStaticIP();
void startListeningGMAC();
void stopListeningGMAC();
void interruptGMAC();
void processPacketIP();
void processPacketTCP();
void sendTCPACK(uint8_t);
void sendTCPPSHACKandHTTP200OK();
uint16_t ipChecksum(const uint8_t *, int32_t);
uint16_t tcpChecksum(const uint8_t *, const uint8_t *, const uint8_t *, int32_t);
void processPacketARP();
void requestServerUpdate();
void sendARPRequestForGateway();
void initiateTCPConnection();
void sendHTTPGetRequest();
void processPacketICMP();
uint16_t calculateChecksumICMP(uint8_t*, uint16_t);