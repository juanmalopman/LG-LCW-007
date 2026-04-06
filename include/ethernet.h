#pragma once

//
// DEPENDENCIES
//

#include "framework.h"

//
// CONSTANTS
//

#define ETH_TX_BUFFER_SIZE         512U    /* Max Ethernet frame size for TX */
#define ETH_RX_BUFFER_SIZE_WISH    4000U   /* Desired RX frame size — jumbo frames can exceed 1518 bytes */
#define ETH_RX_BUFFER_QUANTITY     4U      /* Minimum 2 RX descriptors required by GMAC */

/* GMAC requires RX buffer sizes to be multiples of 64 bytes. Round up. */
#define ETH_ALIGNMENT_MULTIPLE     64U
#define ETH_ALIGN_UP(N, A)         (((N) + (A) - 1U) & ~((A) - 1U))
#define ETH_RX_BUFFER_SIZE         ETH_ALIGN_UP(ETH_RX_BUFFER_SIZE_WISH, ETH_ALIGNMENT_MULTIPLE)

//
// TYPES
//

/*
 * GMAC transmit buffer descriptor entry.
 * The GMAC DMA engine accesses descriptors as 64-bit pairs; the dummy
 * fields pad each entry to that width.
 */
typedef struct
{
    uint32_t address;      /* Buffer base address (word-aligned) */
    uint32_t status;       /* Transmit control/status flags and length */
    uint32_t dummyAddress; /* Padding — DMA accesses 64-bit chunks */
    uint32_t dummyStatus;  /* Padding — DMA accesses 64-bit chunks */
} tx_desc_gmac_t;

/*
 * GMAC receive buffer descriptor entry.
 *
 * address word layout (see Table 24-2 in the datasheet):
 *   Bits 31:2  — Physical address of the receive buffer (word-aligned)
 *   Bit  1     — Wrap: set on the last descriptor to form a ring
 *   Bit  0     — Ownership: 0 = GMAC may write; GMAC sets to 1 after writing
 *
 * status word layout:
 *   Bit  15    — End of frame (EOF): buffer contains the end of a received frame
 *   Bit  14    — Start of frame (SOF): buffer contains the start of a received frame
 *   Bits 12:0  — Received frame length in bytes
 */
typedef struct
{
    uint32_t address;
    uint32_t status;
} rx_desc_gmac_t;

/* State machine for outbound TCP client connections */
typedef enum
{
    CLIENT_STATE_IDLE         = 0U, /* No active outbound connection */
    CLIENT_STATE_ARP_SENT     = 1U, /* ARP request for gateway dispatched */
    CLIENT_STATE_SYN_SENT     = 2U, /* TCP SYN dispatched */
    CLIENT_STATE_REQUEST_SENT = 3U, /* HTTP GET dispatched */
} client_state_t;

//
// EXTERN GLOBAL VARIABLES
//

extern bool             ip_has_been_broadcasted;
extern volatile uint16_t lamp_red;    /* 8-bit PWM channel split across two circuits */
extern volatile uint16_t lamp_green;
extern volatile uint16_t lamp_blue;
extern volatile uint16_t lamp_white;
extern volatile bool    i2c_lights_update_pending;
extern volatile bool    special_request_get;

//
// FUNCTIONS
//

void ethernet_setup(void);
void ethernet_check_link(void);
void ethernet_interrupt_gmac(void);
void ethernet_request_server_update(void);