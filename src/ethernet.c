//
// DEPENDENCIES
//

#include "framework.h"
#include "tick.h"
#include "secrets.h"
#include "ethernet.h"
#include "rtt.h"

//
// CONSTANTS
//

/* TX descriptor status-word flag bits (see GMAC TX buffer descriptor table) */
constexpr uint32_t ETH_TXDESC_LAST_BUF_Pos  = 15U; /* Bit 15 — Last buffer in frame */
constexpr uint32_t ETH_TXDESC_USED_Pos       = 30U; /* Bit 30 — Ownership: 1 = CPU-owned (used) */
constexpr uint32_t ETH_TXDESC_WRAP_Pos       = 31U; /* Bit 31 — Wrap: marks end of descriptor ring */
constexpr uint32_t ETH_TXDESC_LAST_BUF_Msk   = (1UL << ETH_TXDESC_LAST_BUF_Pos);
constexpr uint32_t ETH_TXDESC_USED_Msk       = (1UL << ETH_TXDESC_USED_Pos);
constexpr uint32_t ETH_TXDESC_WRAP_Msk       = (1UL << ETH_TXDESC_WRAP_Pos);

/* RX descriptor address-word flag bits */
constexpr uint32_t ETH_RXDESC_OWNERSHIP_Msk  = 0x00000001UL; /* Bit 0 — Ownership: 1 = MCU-owned */
constexpr uint32_t ETH_RXDESC_WRAP_Msk       = 0x00000002UL; /* Bit 1 — Wrap: last descriptor in ring */
constexpr uint32_t ETH_RXDESC_ADDR_Msk       = 0xFFFFFFFCUL; /* Bits 31:2 — Buffer base address */

/* RX descriptor status-word flag bits */
constexpr uint32_t ETH_RXDESC_SOF_Pos        = 14U; /* Bit 14 — Start of frame */
constexpr uint32_t ETH_RXDESC_EOF_Pos        = 15U; /* Bit 15 — End of frame */
constexpr uint32_t ETH_RXDESC_SOF_Msk        = (1UL << ETH_RXDESC_SOF_Pos);
constexpr uint32_t ETH_RXDESC_EOF_Msk        = (1UL << ETH_RXDESC_EOF_Pos);

/* Ethernet / IP / TCP protocol constants */
constexpr uint16_t ETH_ETHERTYPE_IP          = 0x0800U; /* EtherType — IPv4 */
constexpr uint16_t ETH_ETHERTYPE_ARP         = 0x0806U; /* EtherType — ARP */
constexpr uint8_t  ETH_IP_PROTO_ICMP         = 0x01U;   /* IP protocol number — ICMP */
constexpr uint8_t  ETH_IP_PROTO_TCP          = 0x06U;   /* IP protocol number — TCP */
constexpr uint8_t  ETH_IP_VERSION4           = 4U;      /* IPv4 version nibble */
constexpr uint8_t  ETH_ARP_OPCODE_REQUEST_HI = 0x00U;   /* ARP opcode byte 0 — Request */
constexpr uint8_t  ETH_ARP_OPCODE_REQUEST_LO = 0x01U;   /* ARP opcode byte 1 — Request */
constexpr uint8_t  ETH_ARP_OPCODE_REPLY_HI   = 0x00U;   /* ARP opcode byte 0 — Reply */
constexpr uint8_t  ETH_ARP_OPCODE_REPLY_LO   = 0x02U;   /* ARP opcode byte 1 — Reply */

/* TCP flag byte values (offset +13 in TCP header) */
constexpr uint8_t  ETH_TCP_FLAG_SYN          = 0x02U;
constexpr uint8_t  ETH_TCP_FLAG_ACK          = 0x10U;
constexpr uint8_t  ETH_TCP_FLAG_FIN          = 0x01U;
constexpr uint8_t  ETH_TCP_FLAG_PSH          = 0x08U;
constexpr uint8_t  ETH_TCP_FLAG_SYN_ACK      = (ETH_TCP_FLAG_SYN | ETH_TCP_FLAG_ACK);
constexpr uint8_t  ETH_TCP_FLAG_FIN_ACK      = (ETH_TCP_FLAG_FIN | ETH_TCP_FLAG_ACK);
constexpr uint8_t  ETH_TCP_FLAG_PSH_ACK_FIN  = (ETH_TCP_FLAG_PSH | ETH_TCP_FLAG_ACK | ETH_TCP_FLAG_FIN);
constexpr uint8_t  ETH_TCP_FLAG_PSH_ACK      = (ETH_TCP_FLAG_PSH | ETH_TCP_FLAG_ACK);

/* Frame/header size constants */
constexpr uint16_t ETH_HEADER_LEN            = 14U;  /* Ethernet header length (bytes) */
constexpr uint16_t ETH_ARP_PAYLOAD_LEN       = 28U;  /* ARP payload length (bytes) */
constexpr uint16_t ETH_ARP_FRAME_LEN         = (ETH_HEADER_LEN + ETH_ARP_PAYLOAD_LEN); /* 42 bytes */
constexpr uint16_t ETH_IP_HEADER_LEN_MIN     = 20U;  /* Minimum IPv4 header length (bytes) */
constexpr uint16_t ETH_TCP_HEADER_LEN_BASE   = 20U;  /* TCP header without options (bytes) */
constexpr uint16_t ETH_TCP_HEADER_LEN_SYNOPT = 24U;  /* TCP header with MSS option appended (bytes) */
constexpr uint16_t ETH_MIN_FRAME_LEN         = 60U;  /* Minimum Ethernet frame payload (bytes) */
constexpr uint16_t ETH_TCP_WINDOW_SIZE       = 0x7210U; /* Advertised TCP window size (29200 bytes) */

/* IP fragmentation mask — More Fragments flag + Fragment Offset */
constexpr uint16_t ETH_IP_FRAG_Msk           = 0x3FFFU;

/* IPv4 header field byte offsets (relative to start of IP header) */
constexpr uint16_t ETH_IP_OFF_FRAG           = 6U;  /* Flags + Fragment Offset */
constexpr uint16_t ETH_IP_OFF_PROTOCOL       = 9U;  /* Protocol number */
constexpr uint16_t ETH_IP_OFF_SRC_IP         = 12U; /* Source IP address */

/* TCP header field byte offsets (relative to start of TCP header) */
constexpr uint16_t ETH_TCP_OFF_SRC_PORT      = 0U;  /* Source port */
constexpr uint16_t ETH_TCP_OFF_DST_PORT      = 2U;  /* Destination port */
constexpr uint16_t ETH_TCP_OFF_SEQ           = 4U;  /* Sequence number */
constexpr uint16_t ETH_TCP_OFF_ACK           = 8U;  /* Acknowledgement number */
constexpr uint16_t ETH_TCP_OFF_DATA_OFFSET   = 12U; /* Data offset (header length) */
constexpr uint16_t ETH_TCP_OFF_FLAGS         = 13U; /* Control flags */
constexpr uint16_t ETH_TCP_OFF_WINDOW        = 14U; /* Window size */
constexpr uint16_t ETH_TCP_OFF_CHECKSUM      = 16U; /* Checksum */
constexpr uint16_t ETH_TCP_OFF_URGENT        = 18U; /* Urgent pointer */

/* GMAC PHY Maintenance Register — WRITE operation for PHY register 0 (Basic Control) */
constexpr uint32_t ETH_MAN_WRITE_PHY_REG0 =
    GMAC_MAN_CLTTO_Msk                |   /* Bit 30 — CLTTO: Clause 22 operation */
    GMAC_MAN_OP(1U)                   |   /* Bits 29:28 — OP = 0b01: Write */
    GMAC_MAN_PHYA(0U)                 |   /* Bits 27:23 — PHYA = 0: broadcast address */
    GMAC_MAN_REGA(0U)                 |   /* Bits 22:18 — REGA = 0: Basic Control register */
    GMAC_MAN_WTN(2U);                     /* Bits 17:16 — WTN = 0b10: mandatory fixed value */

/* GMAC PHY Maintenance Register — READ operation for PHY register 0 (Basic Control) */
constexpr uint32_t ETH_MAN_READ_PHY_REG0 =
    GMAC_MAN_CLTTO_Msk                |   /* Bit 30 — CLTTO: Clause 22 operation */
    GMAC_MAN_OP(2U)                   |   /* Bits 29:28 — OP = 0b01: Read */
    GMAC_MAN_PHYA(0U)                 |   /* Bits 27:23 — PHYA = 0: broadcast address */
    GMAC_MAN_REGA(0U)                 |   /* Bits 22:18 — REGA = 0: Basic Control register */
    GMAC_MAN_WTN(2U);                     /* Bits 17:16 — WTN = 0b10: mandatory fixed value */

/* GMAC PHY Maintenance Register — READ operation for PHY register 1 (Basic Status) */
constexpr uint32_t ETH_MAN_READ_PHY_REG1 =
    GMAC_MAN_CLTTO_Msk                |   /* Bit 30 — CLTTO: Clause 22 operation */
    GMAC_MAN_OP(2U)                   |   /* Bits 29:28 — OP = 0b10: Read */
    GMAC_MAN_PHYA(0U)                 |   /* Bits 27:23 — PHYA = 0: broadcast address */
    GMAC_MAN_REGA(1U)                 |   /* Bits 22:18 — REGA = 1: Basic Status register */
    GMAC_MAN_WTN(2U);                     /* Bits 17:16 — WTN = 0b10: mandatory fixed value */

/* PHY Basic Control (REG0) bit positions */
constexpr uint32_t ETH_PHY_REG0_FULLDUP_Pos     = 8U;  /* Bit 8 — Full-Duplex enable */
constexpr uint32_t ETH_PHY_REG0_AUTONEG_EN_Pos  = 12U; /* Bit 12 — Auto-Negotiation enable */

/* PHY Basic Status register (REG1) bit positions */
constexpr uint32_t ETH_PHY_REG1_LINK_UP_Pos     = 2U;  /* Bit 2 — Link Status: 1 = link up */
constexpr uint32_t ETH_PHY_REG1_SPEED_100_FULL_Pos  = 14U; /* Bit 14 — 100BASE-TX full-duplex capable */
constexpr uint32_t ETH_PHY_REG1_SPEED_100_HALF_Pos  = 13U; /* Bit 13 — 100BASE-TX half-duplex capable */
constexpr uint32_t ETH_PHY_REG1_SPEED_10_FULL_Pos   = 12U; /* Bit 12 — 10BASE-TX full-duplex capable */
constexpr uint32_t ETH_PHY_REG1_SPEED_10_HALF_Pos   = 11U; /* Bit 11 — 10BASE-TX half-duplex capable */


/* NVIC register addresses for GMAC (IRQ 84) */
/* IRQ 84: register index = 84 / 32 = 2, bit position = 84 % 32 = 20 */
constexpr uint32_t ETH_NVIC_ICPR2_ADDR          = 0xE000E288UL; /* Interrupt Clear-Pending Register 2 */
constexpr uint32_t ETH_NVIC_IPR21_ADDR          = 0xE000E454UL; /* Interrupt Priority Register for IRQ 84 */
constexpr uint32_t ETH_NVIC_ISER2_ADDR          = 0xE000E108UL; /* Interrupt Set-Enable Register 2 */
constexpr uint32_t ETH_NVIC_GMAC_BIT_Pos        = 20U;          /* Bit 20 within the NVIC word registers */
constexpr uint8_t  ETH_NVIC_GMAC_PRIORITY       = (0x3U << 5U); /* GMAC interrupt priority level 3 */

/* Timeout budget for TX-complete polling (ms) */
constexpr uint32_t ETH_TIMEOUT_TX_COMPLETE_MS   = 100U;
/* Timeout budget for PHY MDIO idle polling (ms) */
constexpr uint32_t ETH_TIMEOUT_MDIO_IDLE_MS     = 100U;
/* Timeout budget for link check loop (ms) */
constexpr uint32_t ETH_TIMEOUT_LINK_CHECK_MS    = 5000U;
/* Pause between link polling attempts (ms) */
constexpr uint32_t ETH_TIMEOUT_LINK_RETRY_MS    = 50U;

/* Force a volatile register read without using the result — prevents the compiler
 * from optimizing away reads that are needed purely for their hardware side-effects */
#define CONSUME_REG_READ(reg)  do { (void)(reg); } while (0)

//
// GLOBAL VARIABLES
//

__attribute__((aligned(8))) rx_desc_gmac_t rx_descriptors[ETH_RX_BUFFER_QUANTITY] = {0};
__attribute__((aligned(8))) uint8_t        rx_buffers[ETH_RX_BUFFER_QUANTITY][ETH_RX_BUFFER_SIZE];
uint8_t rx_descriptor_read_idx = ETH_RX_BUFFER_QUANTITY - 1U;

__attribute__((aligned(8))) tx_desc_gmac_t tx_descriptor = {0};
__attribute__((aligned(8))) uint8_t        tx_buffer[ETH_TX_BUFFER_SIZE];

uint32_t seq_mcu              = 0U;
uint8_t  mac_remote_host[6U]  = {0U};
uint8_t  ip_remote_host[4U]   = {0U};
uint16_t port_remote_host     = 0U;
uint32_t seq_remote_host      = 0U;
bool     ip_has_been_broadcasted = false;
uint32_t ip_header_len        = 0U;
uint16_t rx_tcp_payload_len   = 0U;

volatile uint16_t lamp_red    = 0U; /* LEDs have 8-bit PWM but are split across 2 circuits per channel */
volatile uint16_t lamp_green  = 0U;
volatile uint16_t lamp_blue   = 0U;
volatile uint16_t lamp_white  = 0U;
volatile bool     i2c_lights_update_pending = false;
bool              lighting_state_requested  = false;
volatile bool     special_request_get       = false;

/* Client-mode globals (used when acting as TCP client to update the public IP) */
uint8_t        mac_gateway[6U] = {0U}; /* Gateway MAC — learned via ARP */
client_state_t client_state    = CLIENT_STATE_IDLE;

//
// FORWARD DECLARATIONS
//

static void     internal_tx_restart_and_start(void);
static bool     internal_tx_wait_complete(const char *context);
static void     internal_setup_pins(void);
static void     internal_setup_conf(void);
static bool     internal_broadcast_static_ip(void);
static void     internal_start_listening(void);
static void     internal_stop_listening(void);
static void     internal_process_packet_ip(rx_desc_gmac_t *desc, uint8_t *buf);
static void     internal_process_packet_tcp(rx_desc_gmac_t *desc, uint8_t *buf);
static void     internal_process_http_get(rx_desc_gmac_t *desc, uint8_t *buf, uint32_t payload_start);
static void     internal_send_tcp_ack(uint8_t flags);
static void     internal_send_tcp_psh_ack_http_200_ok(rx_desc_gmac_t *desc);
static void     internal_process_packet_arp(uint8_t *buf);
static void     internal_send_arp_request_for_gateway(void);
static void     internal_initiate_tcp_connection(void);
static void     internal_send_http_get_request(void);
static void     internal_process_packet_icmp(uint8_t *buf);
static uint16_t internal_calculate_inet_checksum(uint8_t *data, uint16_t length);
static void     internal_build_eth_header(const uint8_t *dst_mac, uint16_t ethertype);
static void     internal_build_ipv4_header(uint16_t total_ip_len, uint8_t protocol,
                                            const uint8_t *src_ip, const uint8_t *dst_ip);

//
// FUNCTIONS
//

/*
 * Disable TX, re-enable TX (resets the Transmit Queue Pointer to the start of
 * the descriptor list), then write TSTART to kick off transmission.
 */
static void internal_tx_restart_and_start(void)
{
    // 24.9.1 GMAC Network Control Register
    GMAC_REGS->GMAC_NCR &= ~GMAC_NCR_TXEN_Msk;  /* Disable transmitter — resets queue pointer */
    GMAC_REGS->GMAC_NCR |=  GMAC_NCR_TXEN_Msk;  /* Re-enable transmitter */
    GMAC_REGS->GMAC_NCR |=  GMAC_NCR_TSTART_Msk; /* Bit 9 — TSTART: start transmission */
}

/*
 * Poll the Transmit Status Register until TXCOMP is set or the timeout expires.
 * Clears TXCOMP by writing 1 on success.
 * Returns true on success, false on timeout.
 */
static bool internal_tx_wait_complete(const char *context)
{
    uint32_t timeoutMillis = millis + ETH_TIMEOUT_TX_COMPLETE_MS;
    bool     result        = false;

    // 24.9.6 GMAC Transmit Status Register
    while ((GMAC_REGS->GMAC_TSR & GMAC_TSR_TXCOMP_Msk) == 0U)
    {
        if (millis > timeoutMillis)
        {
            rtt_console("\nError: Timed out waiting for TX complete: ");
            rtt_console(context);
            break;
        }
    }

    if ((GMAC_REGS->GMAC_TSR & GMAC_TSR_TXCOMP_Msk) != 0U)
    {
        // 24.9.6 GMAC Transmit Status Register — clear TXCOMP by writing 1
        GMAC_REGS->GMAC_TSR = GMAC_TSR_TXCOMP_Msk;
        result = true;
    }

    return result;
}

/*
 * Write the 14-byte Ethernet header into tx_buffer[0..13].
 * Copies dst_mac into bytes 0..5, mac_mcu into bytes 6..11, and writes ethertype
 * big-endian into bytes 12..13.
 */
static void internal_build_eth_header(const uint8_t *dst_mac, uint16_t ethertype)
{
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i]      = dst_mac[i]; }
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i + 6U] = mac_mcu[i]; }
    tx_buffer[12U] = (uint8_t)(ethertype >> 8U);
    tx_buffer[13U] = (uint8_t)(ethertype & 0xFFU);
}

/*
 * Write a minimal IPv4 header (IHL=5, no options) into tx_buffer[14..33].
 * Checksum bytes 24..25 are zeroed as a placeholder for hardware offload.
 */
static void internal_build_ipv4_header(uint16_t total_ip_len, uint8_t protocol,
                                        const uint8_t *src_ip, const uint8_t *dst_ip)
{
    tx_buffer[14U] = 0x45U;                                         /* Version 4, IHL = 5 words */
    tx_buffer[15U] = 0x00U;                                         /* DSCP + ECN */
    tx_buffer[16U] = (uint8_t)(total_ip_len >> 8U);
    tx_buffer[17U] = (uint8_t)(total_ip_len & 0xFFU);
    tx_buffer[18U] = 0x00U; tx_buffer[19U] = 0x00U;                 /* Identification */
    tx_buffer[20U] = 0x40U; tx_buffer[21U] = 0x00U;                 /* Flags: Don't Fragment; Fragment Offset = 0 */
    tx_buffer[22U] = 64U;                                            /* TTL */
    tx_buffer[23U] = protocol;                                       /* Protocol */
    tx_buffer[24U] = 0x00U; tx_buffer[25U] = 0x00U;                 /* Checksum placeholder (HW offload) */
    for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[26U + i] = src_ip[i]; } /* Source IP */
    for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[30U + i] = dst_ip[i]; } /* Destination IP */
}

void ethernet_setup(void)
{
    internal_setup_pins();
    // setupConfGMAC();
    internal_setup_conf();
    ip_has_been_broadcasted = false;
}

static void internal_setup_pins(void)
{
    // Configure GMAC pin multiplexing. Peripheral 'L' (value 0xB) = GMAC.
    // SIGNAL:    PIN#:    PINPORT:
    // REFCK      31       PA14
    // TXEN       36       PA17
    // TXD0       37       PA18
    // TXD1       38       PA19
    // CRSDV      35       PA16
    // RXD0       30       PA13
    // RXD1       29       PA12
    // RXER       32(GND)  PA15
    // MDC        27       PB14
    // MDIO       28       PB15

    // 32.8.13 Peripheral Multiplexing n
    // PORTA PMUX registers: base 0x41008000, offset 0x30 + n (one byte per pin pair)
    PORT_REGS->GROUP[0].PORT_PMUX[6] = PORT_PMUX_PMUXO(MUX_PA13L_GMAC_GRX0) |   /* PA13 → peripheral L (GRX0) */
                                       PORT_PMUX_PMUXE(MUX_PA12L_GMAC_GRX1);    /* PA12 → peripheral L (GRX1) */

    PORT_REGS->GROUP[0].PORT_PMUX[7] = PORT_PMUX_PMUXO(MUX_PA15L_GMAC_GRXER) |  /* PA15 → peripheral L (RXER) */
                                       PORT_PMUX_PMUXE(MUX_PA14L_GMAC_GTXCK);   /* PA14 → peripheral L (GTXCK) */

    PORT_REGS->GROUP[0].PORT_PMUX[8] = PORT_PMUX_PMUXO(MUX_PA17L_GMAC_GTXEN) |  /* PA17 → peripheral L (TXEN) */
                                       PORT_PMUX_PMUXE(MUX_PA16L_GMAC_GRXDV);   /* PA16 → peripheral L (GRXDV) */

    PORT_REGS->GROUP[0].PORT_PMUX[9] = PORT_PMUX_PMUXO(MUX_PA19L_GMAC_GTX1) |   /* PA19 → peripheral L (TXD1) */
                                       PORT_PMUX_PMUXE(MUX_PA18L_GMAC_GTX0);    /* PA18 → peripheral L (TXD0) */

    // PMUX — index is port-relative pin / 2 (16 bits per pin).
    PORT_REGS->GROUP[0].PORT_PMUX[(PIN_PA12L_GMAC_GRX1  % 32) / 2] = PORT_PMUX_PMUXO(MUX_PA13L_GMAC_GRX0)  | PORT_PMUX_PMUXE(MUX_PA12L_GMAC_GRX1);
    PORT_REGS->GROUP[0].PORT_PMUX[(PIN_PA14L_GMAC_GTXCK % 32) / 2] = PORT_PMUX_PMUXO(MUX_PA15L_GMAC_GRXER) | PORT_PMUX_PMUXE(MUX_PA14L_GMAC_GTXCK);
    PORT_REGS->GROUP[0].PORT_PMUX[(PIN_PA16L_GMAC_GRXDV % 32) / 2] = PORT_PMUX_PMUXO(MUX_PA17L_GMAC_GTXEN) | PORT_PMUX_PMUXE(MUX_PA16L_GMAC_GRXDV);
    PORT_REGS->GROUP[0].PORT_PMUX[(PIN_PA18L_GMAC_GTX0  % 32) / 2] = PORT_PMUX_PMUXO(MUX_PA19L_GMAC_GTX1)  | PORT_PMUX_PMUXE(MUX_PA18L_GMAC_GTX0);
    PORT_REGS->GROUP[1].PORT_PMUX[(PIN_PB14L_GMAC_GMDC  % 32) / 2] = PORT_PMUX_PMUXO(MUX_PB15L_GMAC_GMDIO) | PORT_PMUX_PMUXE(MUX_PB14L_GMAC_GMDC);

    // 32.8.13 Peripheral Multiplexing n — enable mux and input buffer for each pin.
    // PINCFG — index is port-relative pin number.
    PORT_REGS->GROUP[0].PORT_PINCFG[PIN_PA12L_GMAC_GRX1  % 32] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;
    PORT_REGS->GROUP[0].PORT_PINCFG[PIN_PA13L_GMAC_GRX0  % 32] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;
    PORT_REGS->GROUP[0].PORT_PINCFG[PIN_PA14L_GMAC_GTXCK % 32] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;
    PORT_REGS->GROUP[0].PORT_PINCFG[PIN_PA15L_GMAC_GRXER % 32] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;
    PORT_REGS->GROUP[0].PORT_PINCFG[PIN_PA16L_GMAC_GRXDV % 32] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;
    PORT_REGS->GROUP[0].PORT_PINCFG[PIN_PA17L_GMAC_GTXEN % 32] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;
    PORT_REGS->GROUP[0].PORT_PINCFG[PIN_PA18L_GMAC_GTX0  % 32] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;
    PORT_REGS->GROUP[0].PORT_PINCFG[PIN_PA19L_GMAC_GTX1  % 32] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;
    PORT_REGS->GROUP[1].PORT_PINCFG[PIN_PB14L_GMAC_GMDC  % 32] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;
    PORT_REGS->GROUP[1].PORT_PINCFG[PIN_PB15L_GMAC_GMDIO % 32] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;
}

static void internal_setup_conf(void)
{
    // 24.9.1 GMAC Network Control Register
    GMAC_REGS->GMAC_NCR = GMAC_NCR_MPE_Msk; /* Bit 4 — MPE: enable the Management Port (MDIO/MDC) */

    // 24.9.2 GMAC Network Configuration Register
    GMAC_REGS->GMAC_NCFGR = GMAC_NCFGR_CLK_MCK48 | /* Bits 20:18 — CLK = 3: MDC = MCK/48 (MCK up to 120 MHz) */
                             GMAC_NCFGR_JFRAME_Msk | /* Bit 3 — JFRAME: accept jumbo frames up to 10240 bytes */
                             GMAC_NCFGR_SPD_Msk;     /* Bit 0 — SPD: 100 Mbps operation */

    // 24.9.14 GMAC PHY Maintenance Register — issue a Clause 22 write of PHY Basic Control (REG 0)
    GMAC_REGS->GMAC_MAN =   ETH_MAN_WRITE_PHY_REG0                  |
                            (1UL << ETH_PHY_REG0_AUTONEG_EN_Pos)    |   /* Enable auto-negotiation */
                            (1UL << ETH_PHY_REG0_FULLDUP_Pos);          /* Enable full-duplex */

    uint32_t timeoutMillis = millis + ETH_TIMEOUT_MDIO_IDLE_MS;

    // 24.9.3 GMAC Network Status Register — wait for the PHY management logic to become idle
    while (((GMAC_REGS->GMAC_NSR & GMAC_NSR_IDLE_Msk) == 0U) && (millis <= timeoutMillis)) { /* Wait */ }

    if ((GMAC_REGS->GMAC_NSR & GMAC_NSR_IDLE_Msk) == 0U)
    {
        rtt_console("\nError setting GMAC up.");
    }

    // 24.9.14 GMAC PHY Maintenance Register — issue a Clause 22 read of PHY Basic Control (REG 0)
    GMAC_REGS->GMAC_MAN =   ETH_MAN_READ_PHY_REG0;

    timeoutMillis = millis + ETH_TIMEOUT_MDIO_IDLE_MS;

    // 24.9.3 GMAC Network Status Register — wait for the PHY management logic to become idle
    while (((GMAC_REGS->GMAC_NSR & GMAC_NSR_IDLE_Msk) == 0U) && (millis <= timeoutMillis)) { /* Wait */ }

    if ((GMAC_REGS->GMAC_NSR & GMAC_NSR_IDLE_Msk) == 0U)
    {
        rtt_console("\nError reading PHY Basic Control register (REG 0).");
    }
    else
    {
        // 24.9.14 GMAC PHY Maintenance Register — read back PHY Basic Control register data
        if ((GMAC_REGS->GMAC_MAN & (1UL << ETH_PHY_REG0_AUTONEG_EN_Pos)) != 0U) { rtt_console("\nGMAC: Auto-Negotiation requested.");  }
        else                                                                    { rtt_console("\nGMAC: Auto-Negotiation not requested."); }

        if ((GMAC_REGS->GMAC_MAN & (1UL << ETH_PHY_REG0_FULLDUP_Pos)) != 0U)    { rtt_console("\nGMAC: Full-duplex capability requested."); }
        else                                                                    { rtt_console("\nGMAC: Half-duplex capability requested."); }
    }

    // -----------------------------------------------------------------------
    // Configure RX descriptor ring
    // -----------------------------------------------------------------------
    for (uint32_t i = 0U; i < ETH_RX_BUFFER_QUANTITY; i++)
    {
        rx_descriptors[i].address = (uint32_t)&rx_buffers[i] & ETH_RXDESC_ADDR_Msk; /* Word-align; Bit 0 = 0 (GMAC owns) */
        rx_descriptors[i].status  = 0U;
    }
    /* Mark last descriptor as wrap to form a ring */
    rx_descriptors[ETH_RX_BUFFER_QUANTITY - 1U].address |= ETH_RXDESC_WRAP_Msk;

    // 24.9.7 GMAC Receive Buffer Queue Base Address Register
    GMAC_REGS->GMAC_RBQB = (uint32_t)rx_descriptors; /* Bits 31:2 — ADDR: base of the receive descriptor ring */

    // 24.9.5 GMAC DMA Configuration Register
    GMAC_REGS->GMAC_DCFGR = GMAC_DCFGR_TXCOEN_Msk                          |  /* Bit 11 — TXCOEN: hardware TX checksum offload */
                             GMAC_DCFGR_DRBS(ETH_RX_BUFFER_SIZE / ETH_ALIGNMENT_MULTIPLE); /* Bits 23:16 — DRBS: RX buffer size in 64-byte units */

    // -----------------------------------------------------------------------
    // Configure TX descriptor (single-entry ring)
    // -----------------------------------------------------------------------
    tx_descriptor.address     = (uint32_t)&tx_buffer;
    tx_descriptor.status      = ETH_TXDESC_USED_Msk | ETH_TXDESC_WRAP_Msk; /* CPU-owned; wrap = end of ring */
    tx_descriptor.dummyAddress = tx_descriptor.address;
    tx_descriptor.dummyStatus  = tx_descriptor.status;

    // 24.9.8 GMAC Transmit Buffer Queue Base Address Register
    GMAC_REGS->GMAC_TBQB = (uint32_t)&tx_descriptor; /* Bits 31:2 — ADDR: base of the transmit descriptor ring */

    // -----------------------------------------------------------------------
    // Program our MAC address into Specific Address register 0
    // -----------------------------------------------------------------------
    uint32_t sab0 = ((uint32_t)mac_mcu[3] << 24U) |
                    ((uint32_t)mac_mcu[2] << 16U) |
                    ((uint32_t)mac_mcu[1] <<  8U) |
                     (uint32_t)mac_mcu[0];

    uint32_t sat0 = ((uint32_t)mac_mcu[5] << 8U) |
                     (uint32_t)mac_mcu[4];

    // 24.9.22 GMAC Specific Address n Bottom Register (SAB0)
    GMAC_REGS->SA[0].GMAC_SAB = sab0; /* Bits 31:0 — lower 4 bytes of MAC address */

    // 24.9.23 GMAC Specific Address n Top Register (SAT0)
    GMAC_REGS->SA[0].GMAC_SAT = sat0; /* Bits 15:0 — upper 2 bytes of MAC address */

    // 24.9.1 GMAC Network Control Register — enable transmitter; receiver stays off until link is confirmed
    GMAC_REGS->GMAC_NCR |= GMAC_NCR_TXEN_Msk; /* Bit 3 — TXEN: enable the GMAC transmitter */
}

void ethernet_check_link(void)
{
    uint32_t timeoutMillisMain = millis + ETH_TIMEOUT_LINK_CHECK_MS;

    while (millis < timeoutMillisMain)
    {
        // 24.9.14 GMAC PHY Maintenance Register — read PHY Basic Status register (reg 1)
        GMAC_REGS->GMAC_MAN = ETH_MAN_READ_PHY_REG1;

        uint32_t timeoutMillis = millis + ETH_TIMEOUT_MDIO_IDLE_MS;

        // 24.9.3 GMAC Network Status Register — wait for MDIO read to complete
        while (((GMAC_REGS->GMAC_NSR & GMAC_NSR_IDLE_Msk) == 0U) && (millis <= timeoutMillis)) { /* Wait */ }

        if ((GMAC_REGS->GMAC_NSR & GMAC_NSR_IDLE_Msk) == 0U)
        {
            rtt_console("\nFailed to read MDIO and MDC registers. Restarting PHY setup...");
            ethernet_setup();
            return;
        }

        // 24.9.14 GMAC PHY Maintenance Register — check link status bit in the returned DATA field
        if ((GMAC_REGS->GMAC_MAN & (1UL << ETH_PHY_REG1_LINK_UP_Pos)) != 0U)
        {
            if (!ip_has_been_broadcasted)
            {
                if      ((GMAC_REGS->GMAC_MAN & (1UL << ETH_PHY_REG1_SPEED_100_FULL_Pos)) != 0U)    { rtt_console("\nGMAC: Speed 100Mbps Full-duplex"); }
                else if ((GMAC_REGS->GMAC_MAN & (1UL << ETH_PHY_REG1_SPEED_100_HALF_Pos)) != 0U)    { rtt_console("\nGMAC: Speed 100Mbps Half-duplex"); }
                else if ((GMAC_REGS->GMAC_MAN & (1UL << ETH_PHY_REG1_SPEED_10_FULL_Pos)) != 0U)     { rtt_console("\nGMAC: Speed 10Mbps Full-duplex"); }
                else if ((GMAC_REGS->GMAC_MAN & (1UL << ETH_PHY_REG1_SPEED_10_HALF_Pos)) != 0U)     { rtt_console("\nGMAC: Speed 10Mbps Half-duplex"); }
                else                                                                                { rtt_console("\nGMAC: Couldn't query negotiated speed and duplex"); }

                rtt_console("\nGMAC: Link is up !");
                if (internal_broadcast_static_ip())
                {
                    internal_start_listening();
                }
            }
            return;
        }

        timeoutMillis = millis + ETH_TIMEOUT_LINK_RETRY_MS;
        while (millis <= timeoutMillis) { /* Brief pause before re-polling */ }
    }

    rtt_console("\nGMAC: Link is down. Restarting PHY setup...");
    internal_stop_listening();
    ethernet_setup();
}

static bool internal_broadcast_static_ip(void)
{
    // --- Ethernet header (14 bytes) ---
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i]       = 0xFFU; }     /* Destination: broadcast */
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i + 6U]  = mac_mcu[i]; } /* Source: our MAC */
    tx_buffer[12U] = (uint8_t)(ETH_ETHERTYPE_ARP >> 8U);
    tx_buffer[13U] = (uint8_t)(ETH_ETHERTYPE_ARP & 0xFFU);

    // --- ARP payload (28 bytes) — Gratuitous ARP Request ---
    tx_buffer[14U] = 0x00U; tx_buffer[15U] = 0x01U; /* Hardware Type: Ethernet */
    tx_buffer[16U] = 0x08U; tx_buffer[17U] = 0x00U; /* Protocol Type: IPv4 */
    tx_buffer[18U] = 6U;                             /* Hardware Address Length */
    tx_buffer[19U] = 4U;                             /* Protocol Address Length */
    tx_buffer[20U] = ETH_ARP_OPCODE_REQUEST_HI;
    tx_buffer[21U] = ETH_ARP_OPCODE_REQUEST_LO;     /* Opcode: Request */
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i + 22U] = mac_mcu[i]; } /* Sender MAC */
    for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[i + 28U] = ip_mcu[i];  } /* Sender IP */
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i + 32U] = 0x00U;     } /* Target MAC: don't care */
    for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[i + 38U] = ip_mcu[i];  } /* Target IP: our IP → gARP */

    // Set TX descriptor: frame length + Last Buffer flag; CPU releases ownership (USED = 0)
    tx_descriptor.status = (uint32_t)ETH_ARP_FRAME_LEN | ETH_TXDESC_LAST_BUF_Msk;

    internal_tx_restart_and_start();

    if (!internal_tx_wait_complete("gARP"))
    {
        ethernet_setup();
        return false;
    }

    rtt_console("\ngARP packet sent successfully!");
    ip_has_been_broadcasted = true;
    return true;
}

static void internal_start_listening(void)
{
    // 24.9.10 GMAC Interrupt Status Register — read to clear any pending flags
    CONSUME_REG_READ(GMAC_REGS->GMAC_ISR); /* Side-effect read to flush ISR */

    // 24.9.11 GMAC Interrupt Enable Register
    GMAC_REGS->GMAC_IER = GMAC_IER_RCOMP_Msk; /* Bit 1 — RCOMP: enable Receive Complete interrupt */

    // 6.3 NVIC Programmers Model — ARM Cortex-M4 TRM
    // GMAC, IRQ 84 → register index 2, bit position 20
    (*(volatile uint32_t *)ETH_NVIC_ICPR2_ADDR) = (1UL << ETH_NVIC_GMAC_BIT_Pos); /* Clear any pending state */
    (*(volatile uint8_t  *)ETH_NVIC_IPR21_ADDR) = ETH_NVIC_GMAC_PRIORITY;          /* Set interrupt priority */
    (*(volatile uint32_t *)ETH_NVIC_ISER2_ADDR) = (1UL << ETH_NVIC_GMAC_BIT_Pos); /* Enable the interrupt */

    // 24.9.1 GMAC Network Control Register
    GMAC_REGS->GMAC_NCR |= GMAC_NCR_RXEN_Msk; /* Bit 2 — RXEN: enable the GMAC receiver */
}

static void internal_stop_listening(void)
{
    ip_has_been_broadcasted = false;

    // 24.9.12 GMAC Interrupt Disable Register
    GMAC_REGS->GMAC_IDR = GMAC_IDR_RCOMP_Msk; /* Bit 1 — RCOMP: disable Receive Complete interrupt */

    // 24.9.1 GMAC Network Control Register
    GMAC_REGS->GMAC_NCR &= ~GMAC_NCR_RXEN_Msk; /* Bit 2 — RXEN: disable the GMAC receiver */
}

void ethernet_interrupt_gmac(void)
{
    // 24.9.10 GMAC Interrupt Status Register — identify the source
    if ((GMAC_REGS->GMAC_ISR & GMAC_ISR_RCOMP_Msk) != 0U)
    {
        rtt_console("\nFrame received!");
    }
    else
    {
        rtt_console("\nUnknown interrupt. Restarting PHY setup...");
        ethernet_setup();
    }

    while (true)
    {
        /* Advance to the next descriptor index (ring) */
        uint8_t nextIdx = rx_descriptor_read_idx + 1U;
        if (nextIdx >= ETH_RX_BUFFER_QUANTITY) { nextIdx = 0U; }

        uint32_t addrWord = rx_descriptors[nextIdx].address;

        /* A descriptor is ready when the GMAC has set the ownership bit AND written a non-zero status */
        if (((addrWord & ETH_RXDESC_OWNERSHIP_Msk) == 0U) || (rx_descriptors[nextIdx].status == 0U))
        {
            break;
        }

        rx_descriptor_read_idx = nextIdx;
        rx_desc_gmac_t *desc = &rx_descriptors[rx_descriptor_read_idx];
        uint8_t        *buf  = rx_buffers[rx_descriptor_read_idx];

        uint32_t status = desc->status;


        // ============================================================
        // SAFETY CHECK: GMAC DMA Fragmentation
        // ============================================================
        // Bit 14 = SOF (Start of Frame), Bit 15 = EOF (End of Frame).
        // Scatter-gather for jumbo frames is not implemented — drop fragmented frames.
        bool frameFitsInOneSingleBuffer = (((status & ETH_RXDESC_SOF_Msk) != 0U) &&
                                           ((status & ETH_RXDESC_EOF_Msk) != 0U));

        if (!frameFitsInOneSingleBuffer)
        {
            rtt_console("\nERROR: Received one frame larger than one whole rx_buffer (GMAC DMA fragmentation). Resetting GMAC...");

            /* Return ownership to GMAC for all descriptors that span this jumbo frame */
            for (uint8_t i = 0U; i < ETH_RX_BUFFER_QUANTITY; i++)
            {
                rx_descriptor_read_idx++;
                if (rx_descriptor_read_idx >= ETH_RX_BUFFER_QUANTITY) { rx_descriptor_read_idx = 0U; }

                status = rx_descriptors[rx_descriptor_read_idx].status;
                bool thisHasBoth = (((status & ETH_RXDESC_SOF_Msk) != 0U) &&
                                    ((status & ETH_RXDESC_EOF_Msk) != 0U));
                if (!thisHasBoth)
                {
                    rx_descriptors[rx_descriptor_read_idx].address &= ~ETH_RXDESC_OWNERSHIP_Msk; /* Return to GMAC */
                }
            }

            /* Restore index to the last descriptor processed */
            if (rx_descriptor_read_idx == 0U)
            {
                rx_descriptor_read_idx = (uint8_t)(ETH_RX_BUFFER_QUANTITY - 1U);
            }
            else
            {
                rx_descriptor_read_idx--;
            }
            return;
        }
        // ============================================================

        // ============================================================
        // Process Ethernet header — dispatch by EtherType
        // ============================================================
        for (uint32_t j = 0U; j < 6U; j++) { mac_remote_host[j] = buf[6U + j]; } /* Copy sender MAC */

        uint16_t etherType = ((uint16_t)buf[12U] << 8U) | (uint16_t)buf[13U];

        if (etherType == ETH_ETHERTYPE_IP)
        {
            rtt_console("\nIt's an IP packet!");
            internal_process_packet_ip(desc, buf);
            desc->address &= ~ETH_RXDESC_OWNERSHIP_Msk; /* Release buffer back to GMAC */
        }
        else if (etherType == ETH_ETHERTYPE_ARP)
        {
            rtt_console("\nIt's an ARP packet!");
            internal_process_packet_arp(buf);
            desc->address &= ~ETH_RXDESC_OWNERSHIP_Msk; /* Release buffer back to GMAC */
        }
        else
        {
            rtt_console("\nUnknown ethernet packet header!");
            desc->address &= ~ETH_RXDESC_OWNERSHIP_Msk; /* Release buffer back to GMAC */
            return;
        }
    }

    // 24.9.10 GMAC Interrupt Status Register — clear RCOMP after processing all queued packets
    // CONSUME_REG_READ(GMAC_REGS->GMAC_ISR); /* Side-effect read to flush */
}

static void internal_process_packet_ip(rx_desc_gmac_t *desc, uint8_t *buf)
{
    /* Check IP version nibble (upper 4 bits of byte 14) */
    if ((buf[14U] >> 4U) != ETH_IP_VERSION4)
    {
        rtt_console("\nThe IP packet is not IPv4!");
        desc->address &= ~ETH_RXDESC_OWNERSHIP_Msk;
        return;
    }

    // ============================================================
    // SAFETY CHECK: IP Fragmentation
    // Bit 13 (0x2000) = More Fragments flag; bits 12:0 = Fragment Offset.
    // Drop any fragmented datagram.
    // ============================================================
    uint16_t ipFragmentationRelevantBytes = ((uint16_t)buf[14U + ETH_IP_OFF_FRAG] << 8U) |
                                             (uint16_t)buf[14U + ETH_IP_OFF_FRAG + 1U];
    if ((ipFragmentationRelevantBytes & ETH_IP_FRAG_Msk) != 0U)
    {
        rtt_console("\nReceived data splitted into more than one frame (IP fragmentation). Dropping packet.");
        return;
    }

    /* IP Header Length = lower nibble × 4 */
    ip_header_len = (uint32_t)(buf[14U] & 0x0FU) * 4U;

    for (uint32_t j = 0U; j < 4U; j++) { ip_remote_host[j] = buf[14U + ETH_IP_OFF_SRC_IP + j]; } /* Sender IP */

    uint8_t protocol = buf[14U + ETH_IP_OFF_PROTOCOL];

    if (protocol == ETH_IP_PROTO_TCP)
    {
        rtt_console("\nTCP protocol detected!");
        internal_process_packet_tcp(desc, buf);
    }
    else if (protocol == ETH_IP_PROTO_ICMP)
    {
        rtt_console("\nICMP protocol detected!");
        internal_process_packet_icmp(buf);
    }
    else
    {
        rtt_console("\nThe protocol is not TCP nor ICMP!");
    }
}

static void internal_process_packet_tcp(rx_desc_gmac_t *desc, uint8_t *buf)
{
    uint32_t tcpOffset   = ETH_HEADER_LEN + ip_header_len;
    uint32_t flagBytePos = tcpOffset + ETH_TCP_OFF_FLAGS;

    /* Destination port (our port) — carried in bytes 2:3 of the TCP header */
    port_mcu = ((uint16_t)buf[tcpOffset + ETH_TCP_OFF_DST_PORT] << 8U) |
               (uint16_t)buf[tcpOffset + ETH_TCP_OFF_DST_PORT + 1U];

    /* Source port (remote host) — bytes 0:1 of the TCP header */
    port_remote_host = ((uint16_t)buf[tcpOffset + ETH_TCP_OFF_SRC_PORT] << 8U) |
                        (uint16_t)buf[tcpOffset + ETH_TCP_OFF_SRC_PORT + 1U];

    seq_remote_host = ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 0U] << 24U) |
                      ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 1U] << 16U) |
                      ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 2U] <<  8U) |
                       (uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 3U];

    /* Total IP length (bytes 2:3 of IP header) */
    uint16_t totalIpLength = ((uint16_t)buf[ETH_HEADER_LEN + 2U] << 8U) |
                              (uint16_t)buf[ETH_HEADER_LEN + 3U];

    /* TCP header length = high nibble of byte 12, expressed as 32-bit words × 4 */
    uint8_t tcpHeaderLength = (buf[tcpOffset + ETH_TCP_OFF_DATA_OFFSET] >> 4U) * 4U;

    /* Payload (data) length */
    rx_tcp_payload_len = totalIpLength - (uint16_t)ip_header_len - (uint16_t)tcpHeaderLength;

    uint32_t payloadStartIndex = tcpOffset + (uint32_t)tcpHeaderLength;

    uint8_t flags = buf[flagBytePos];

    if (flags == ETH_TCP_FLAG_SYN)
    {
        rtt_console("\nTCP packet is a SYN request!");
        seq_remote_host++; /* Acknowledge the SYN flag byte */
        internal_send_tcp_ack(ETH_TCP_FLAG_SYN_ACK);
    }
    else if (rx_tcp_payload_len > 0U)
    {
        rtt_console("\nTCP packet contains Payload (Data)!");

        if (client_state != CLIENT_STATE_IDLE)
        {
            /* Acting as client — the payload is the HTTP response to our GET */
            uint16_t payloadEndIndex = (uint16_t)(payloadStartIndex + rx_tcp_payload_len);
            uint16_t ipStartIndex    = 0U;

            /* Trim trailing whitespace */
            while ((payloadEndIndex > (uint16_t)payloadStartIndex) && (buf[payloadEndIndex - 1U] <= 32U))
            {
                payloadEndIndex--;
            }

            /* Scan backwards to find the last space, then take what follows as the IP */
            for (int32_t i = (int32_t)payloadEndIndex - 1; i > (int32_t)payloadStartIndex; i--)
            {
                if (buf[i] == ' ')
                {
                    ipStartIndex = (uint16_t)(i + 1);
                    break;
                }
            }

            if (ipStartIndex != 0U)
            {
                uint32_t ipLength = (uint32_t)payloadEndIndex - (uint32_t)ipStartIndex;

                if ((ipLength > 0U) && (ipLength < 17U))
                {
                    char theReceivedPublicIP[18U] = {0};

                    for (uint32_t i = 0U; i < ipLength; i++)
                    {
                        theReceivedPublicIP[i] = (char)buf[ipStartIndex + i];
                    }

                    bool isValidIP = true;
                    uint8_t index  = 0U;
                    while (theReceivedPublicIP[index] != '\0')
                    {
                        if ((theReceivedPublicIP[index] < '.') || (theReceivedPublicIP[index] > '9'))
                        {
                            isValidIP = false;
                            break;
                        }
                        index++;
                    }

                    if (isValidIP)
                    {
                        rtt_console("\nOur updated local IP is: ");
                        rtt_console(theReceivedPublicIP);
                    }
                    else
                    {
                        rtt_console("\nWARNING: Packet without a trailing IP.");
                    }
                }
                else
                {
                    rtt_console("\nERROR: IP length invalid.");
                }
            }
            else
            {
                rtt_console("\nERROR: Separator space not found searching for an IP.");
            }

            /* ACK the received data; if FIN was also set, reply with FIN-ACK */
            uint32_t incomingSeq = ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 0U] << 24U) |
                                   ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 1U] << 16U) |
                                   ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 2U] <<  8U) |
                                    (uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 3U];

            seq_remote_host = incomingSeq + (uint32_t)rx_tcp_payload_len;

            bool serverSentFin = ((buf[flagBytePos] & ETH_TCP_FLAG_FIN) != 0U);
            uint8_t replyFlags;

            if (serverSentFin)
            {
                client_state = CLIENT_STATE_IDLE;
                seq_remote_host++;
                replyFlags = ETH_TCP_FLAG_FIN_ACK;
                rtt_console("\nSending now FIN-ACK.");
            }
            else
            {
                replyFlags = ETH_TCP_FLAG_ACK;
                rtt_console("\nSending now ACK.");
            }

            internal_send_tcp_ack(replyFlags);
            return;
        }

        /* Acting as server — parse HTTP GET request */
        internal_process_http_get(desc, buf, payloadStartIndex);
    }
    else if (flags == ETH_TCP_FLAG_ACK)
    {
        rtt_console("\nTCP packet is a pure ACK!");
    }
    else if (flags == ETH_TCP_FLAG_FIN_ACK)
    {
        rtt_console("\nTCP packet is a FIN-ACK request!");
        seq_remote_host++;
        client_state = CLIENT_STATE_IDLE;
        internal_send_tcp_ack(ETH_TCP_FLAG_ACK);
    }
    else if (flags == ETH_TCP_FLAG_SYN_ACK)
    {
        rtt_console("\nTCP packet is a SYN-ACK request!");
        if (client_state != CLIENT_STATE_SYN_SENT)
        {
            return; /* Unexpected SYN-ACK — ignore */
        }
        rtt_console("\nNow sending Request...");

        seq_remote_host = ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 0U] << 24U) |
                          ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 1U] << 16U) |
                          ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 2U] <<  8U) |
                           (uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 3U];
        seq_remote_host++; /* Consume the SYN */

        internal_send_http_get_request();
        client_state = CLIENT_STATE_REQUEST_SENT;
    }
    else
    {
        rtt_console("\nUnknown TCP packet!");
    }
}

static void internal_process_http_get(rx_desc_gmac_t *desc, uint8_t *buf, uint32_t payload_start)
{
    if (!((rx_tcp_payload_len > 4U) &&
          (buf[payload_start]      == 'G') &&
          (buf[payload_start + 1U] == 'E') &&
          (buf[payload_start + 2U] == 'T')))
    {
        internal_send_tcp_psh_ack_http_200_ok(desc);
        return;
    }

    rtt_console("\nDetected HTTP GET Request!");

    bool     questionMarkFound = false;
    uint16_t i;
    
    // Calculate absolute end of the payload before we modify payload_start
    uint32_t absolute_payload_end = payload_start + rx_tcp_payload_len;

    for (i = 0U; i < rx_tcp_payload_len; i++)
    {
        if (buf[payload_start + i] == '?')
        {
            payload_start += ((uint32_t)i + 1U);

            uint16_t j = 0U;
            // Use absolute_payload_end instead of rx_tcp_payload_len
            while ((payload_start < absolute_payload_end) && (j < sizeof(password) - 1))
            {
                if (password[j] != buf[payload_start])
                {
                    rtt_console("Wrong password found in GET payload.");
                    internal_send_tcp_psh_ack_http_200_ok(desc);
                    return;
                }
                payload_start++;
                j++;
            }

            if (j < sizeof(password) - 1)
            {
                rtt_console("Incomplete/missing password.");
                internal_send_tcp_psh_ack_http_200_ok(desc);
                return;
            }

            // payload_start    += ((uint32_t)i + 1U); Should be removed
            questionMarkFound  = true;
            break;
        }
    }

    if (questionMarkFound == false)
    {
        rtt_console("No '?' found in GET payload.");
        internal_send_tcp_psh_ack_http_200_ok(desc);
        return;
    }

    /* Request for current lighting state */
    if (buf[payload_start] == 'Z')
    {
        lighting_state_requested = true;
        rtt_console("\nRequest to return current state of lighting received.");
        internal_send_tcp_psh_ack_http_200_ok(desc);
        return;
    }

    /* Special request (More...) */
    if (buf[payload_start] == 'X')
    {
        special_request_get = true;
        rtt_console("\nSpecial request received.");
        internal_send_tcp_psh_ack_http_200_ok(desc);
        return;
    }

    /* Decode 12-byte RGBW lighting value encoded as (value + 'A') triplets */
    uint8_t raw;

    rtt_console("\nRed:\n");
    raw       = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_red  = (uint16_t)((uint16_t)raw << 8U);
    raw       = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_red |= (uint16_t)((uint16_t)raw << 4U);
    raw       = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_red |= (uint16_t)raw;
    rtt_console_number(lamp_red);

    rtt_console("\nGreen:\n");
    raw          = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_green   = (uint16_t)((uint16_t)raw << 8U);
    raw          = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_green  |= (uint16_t)((uint16_t)raw << 4U);
    raw          = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_green  |= (uint16_t)raw;
    rtt_console_number(lamp_green);

    rtt_console("\nBlue:\n");
    raw         = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_blue   = (uint16_t)((uint16_t)raw << 8U);
    raw         = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_blue  |= (uint16_t)((uint16_t)raw << 4U);
    raw         = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_blue  |= (uint16_t)raw;
    rtt_console_number(lamp_blue);

    rtt_console("\nWhite:\n");
    raw          = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_white   = (uint16_t)((uint16_t)raw << 8U);
    raw          = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_white  |= (uint16_t)((uint16_t)raw << 4U);
    raw          = buf[payload_start] - (uint8_t)'A'; payload_start++;
    lamp_white  |= (uint16_t)raw;
    rtt_console_number(lamp_white);

    i2c_lights_update_pending = true;

    internal_send_tcp_psh_ack_http_200_ok(desc);
}

static void internal_send_tcp_ack(uint8_t flags)
{
    // --- Ethernet header (14 bytes) ---
    internal_build_eth_header(mac_remote_host, ETH_ETHERTYPE_IP);

    // --- IPv4 header (20 bytes) ---
    bool     hasSyn     = ((flags & ETH_TCP_FLAG_SYN) != 0U);
    uint16_t tcpLen     = hasSyn ? ETH_TCP_HEADER_LEN_SYNOPT : ETH_TCP_HEADER_LEN_BASE;
    uint16_t ipTotalLen = ETH_IP_HEADER_LEN_MIN + tcpLen;
    uint32_t tcpOffset  = ETH_HEADER_LEN + ETH_IP_HEADER_LEN_MIN;

    internal_build_ipv4_header(ipTotalLen, ETH_IP_PROTO_TCP, ip_mcu, ip_remote_host);

    // --- TCP header ---
    tx_buffer[tcpOffset + ETH_TCP_OFF_SRC_PORT + 0U] = (uint8_t)(port_mcu >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SRC_PORT + 1U] = (uint8_t)(port_mcu & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DST_PORT + 0U] = (uint8_t)(port_remote_host >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DST_PORT + 1U] = (uint8_t)(port_remote_host & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 0U]      = (uint8_t)(seq_mcu >> 24U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 1U]      = (uint8_t)(seq_mcu >> 16U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 2U]      = (uint8_t)(seq_mcu >>  8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 3U]      = (uint8_t)(seq_mcu & 0xFFU);

    /* SYN and FIN each consume one sequence number; pure ACKs do not */
    if (((flags & ETH_TCP_FLAG_SYN) != 0U) || ((flags & ETH_TCP_FLAG_FIN) != 0U))
    {
        seq_mcu++;
    }

    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 0U]      = (uint8_t)(seq_remote_host >> 24U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 1U]      = (uint8_t)(seq_remote_host >> 16U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 2U]      = (uint8_t)(seq_remote_host >>  8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 3U]      = (uint8_t)(seq_remote_host & 0xFFU);

    /* Data Offset: number of 32-bit words in the TCP header */
    uint8_t headerWords = hasSyn ? 6U : 5U;
    tx_buffer[tcpOffset + ETH_TCP_OFF_DATA_OFFSET]    = (uint8_t)(headerWords << 4U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_FLAGS]          = flags;
    tx_buffer[tcpOffset + ETH_TCP_OFF_WINDOW + 0U]    = (uint8_t)(ETH_TCP_WINDOW_SIZE >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_WINDOW + 1U]    = (uint8_t)(ETH_TCP_WINDOW_SIZE & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 0U]  = 0x00U; /* Checksum placeholder */
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 1U]  = 0x00U;
    tx_buffer[tcpOffset + ETH_TCP_OFF_URGENT + 0U]    = 0x00U; /* Urgent Pointer */
    tx_buffer[tcpOffset + ETH_TCP_OFF_URGENT + 1U]    = 0x00U;

    /* Append MSS option when SYN is set — negotiates max segment size */
    if (hasSyn)
    {
        uint16_t mss = (uint16_t)(ETH_RX_BUFFER_SIZE - ETH_HEADER_LEN -
                                  ETH_IP_HEADER_LEN_MIN - ETH_TCP_HEADER_LEN_BASE);
        tx_buffer[tcpOffset + 20U] = 0x02U;                      /* Kind: MSS */
        tx_buffer[tcpOffset + 21U] = 0x04U;                      /* Length: 4 bytes */
        tx_buffer[tcpOffset + 22U] = (uint8_t)(mss >> 8U);
        tx_buffer[tcpOffset + 23U] = (uint8_t)(mss & 0xFFU);
    }

    uint16_t packetLen = ETH_HEADER_LEN + ipTotalLen;
    tx_descriptor.status = (uint32_t)packetLen | ETH_TXDESC_LAST_BUF_Msk;

    internal_tx_restart_and_start();

    if (internal_tx_wait_complete("TCP ACK"))
    {
        rtt_console("\nSome sort of TCP frame (ACK, SYN-ACK, FIN-ACK, SYN) sent successfully!");
    }
}

static void internal_send_tcp_psh_ack_http_200_ok(rx_desc_gmac_t *desc)
{
    // --- 1. Construct HTTP response payload ---
    // Extra null bytes at the end provide space for up to 12 bytes of encoded RGBW data
    char httpResponse[] =
        "HTTP/1.1 200 OK\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Connection: close\r\n"
        "\r\n"
        "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0";

    uint16_t payloadLength = 0U;

    if (lighting_state_requested)
    {
        lighting_state_requested = false;

        /* Find the end of the base HTTP headers */
        while (httpResponse[payloadLength] != '\0') { payloadLength++; }

        /* Encode current RGBW values as (nibble + 'A') characters */
        httpResponse[payloadLength++] = (char)(((lamp_red   >> 8U) & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(((lamp_red   >> 4U) & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(( lamp_red          & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(((lamp_green >> 8U) & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(((lamp_green >> 4U) & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(( lamp_green        & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(((lamp_blue  >> 8U) & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(((lamp_blue  >> 4U) & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(( lamp_blue         & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(((lamp_white >> 8U) & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(((lamp_white >> 4U) & 0x0FU) + (uint8_t)'A');
        httpResponse[payloadLength++] = (char)(( lamp_white        & 0x0FU) + (uint8_t)'A');
    }
    else
    {
        while (httpResponse[payloadLength] != '\0') { payloadLength++; }
    }

    // --- 2. Calculate lengths ---
    uint16_t totalIpLength    = ETH_IP_HEADER_LEN_MIN + ETH_TCP_HEADER_LEN_BASE + payloadLength;
    uint16_t totalPacketLength = ETH_HEADER_LEN + totalIpLength;
    if (totalPacketLength < ETH_MIN_FRAME_LEN) { totalPacketLength = ETH_MIN_FRAME_LEN; }

    uint32_t tcpOffset = ETH_HEADER_LEN + ETH_IP_HEADER_LEN_MIN;

    // --- Ethernet header ---
    internal_build_eth_header(mac_remote_host, ETH_ETHERTYPE_IP);

    // --- IPv4 header ---
    internal_build_ipv4_header(totalIpLength, ETH_IP_PROTO_TCP, ip_mcu, ip_remote_host);

    // --- TCP header ---
    tx_buffer[tcpOffset + ETH_TCP_OFF_SRC_PORT + 0U] = (uint8_t)(port_mcu >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SRC_PORT + 1U] = (uint8_t)(port_mcu & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DST_PORT + 0U] = (uint8_t)(port_remote_host >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DST_PORT + 1U] = (uint8_t)(port_remote_host & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 0U]      = (uint8_t)(seq_mcu >> 24U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 1U]      = (uint8_t)(seq_mcu >> 16U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 2U]      = (uint8_t)(seq_mcu >>  8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 3U]      = (uint8_t)(seq_mcu & 0xFFU);

    seq_remote_host += (uint32_t)rx_tcp_payload_len; /* Advance ACK by payload received */

    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 0U]      = (uint8_t)(seq_remote_host >> 24U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 1U]      = (uint8_t)(seq_remote_host >> 16U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 2U]      = (uint8_t)(seq_remote_host >>  8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 3U]      = (uint8_t)(seq_remote_host & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DATA_OFFSET]    = (uint8_t)((ETH_TCP_HEADER_LEN_BASE / 4U) << 4U); /* Data Offset */
    tx_buffer[tcpOffset + ETH_TCP_OFF_FLAGS]          = ETH_TCP_FLAG_PSH_ACK_FIN;  /* Flags: PSH + ACK + FIN — send and close */
    tx_buffer[tcpOffset + ETH_TCP_OFF_WINDOW + 0U]    = (uint8_t)(ETH_TCP_WINDOW_SIZE >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_WINDOW + 1U]    = (uint8_t)(ETH_TCP_WINDOW_SIZE & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 0U]  = 0x00U; /* Checksum placeholder */
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 1U]  = 0x00U;
    tx_buffer[tcpOffset + ETH_TCP_OFF_URGENT + 0U]    = 0x00U; /* Urgent Pointer */
    tx_buffer[tcpOffset + ETH_TCP_OFF_URGENT + 1U]    = 0x00U;

    // --- Copy HTTP payload ---
    for (uint16_t i = 0U; i < payloadLength; i++)
    {
        tx_buffer[tcpOffset + ETH_TCP_HEADER_LEN_BASE + i] = (uint8_t)httpResponse[i];
    }

    tx_descriptor.status = (uint32_t)totalPacketLength | ETH_TXDESC_LAST_BUF_Msk;

    internal_tx_restart_and_start();
    desc->address &= ~ETH_RXDESC_OWNERSHIP_Msk; /* Release RX buffer while TX is in flight */

    bool sentSuccessfully = internal_tx_wait_complete("HTTP 200 OK");

    if (sentSuccessfully)
    {
        rtt_console("\nHTTP 200 OK Response sent successfully!");
        seq_mcu += (uint32_t)payloadLength; /* Advance sequence by data bytes sent */
        seq_mcu++;                          /* FIN flag consumes one additional sequence number */
    }
    else
    {
        seq_remote_host -= (uint32_t)rx_tcp_payload_len; /* Roll back on failure */
    }
}

static void internal_process_packet_arp(uint8_t *buf)
{
    if ((buf[20U] == ETH_ARP_OPCODE_REQUEST_HI) && (buf[21U] == ETH_ARP_OPCODE_REQUEST_LO))
    {
        /* ARP Request — check if the target IP matches ours */
        for (uint32_t i = 0U; i < 4U; i++)
        {
            if (buf[38U + i] != ip_mcu[i]) { return; }
        }

        rtt_console("\nIt's an ARP packet for us! Sending reply...");

        // --- Ethernet header ---
        internal_build_eth_header(mac_remote_host, ETH_ETHERTYPE_ARP);

        // --- ARP payload ---
        tx_buffer[14U] = 0x00U; tx_buffer[15U] = 0x01U; /* Hardware Type: Ethernet */
        tx_buffer[16U] = 0x08U; tx_buffer[17U] = 0x00U; /* Protocol Type: IPv4 */
        tx_buffer[18U] = 6U;                             /* Hardware Address Length */
        tx_buffer[19U] = 4U;                             /* Protocol Address Length */
        tx_buffer[20U] = ETH_ARP_OPCODE_REPLY_HI;
        tx_buffer[21U] = ETH_ARP_OPCODE_REPLY_LO;       /* Opcode: Reply */
        for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[22U + i] = mac_mcu[i];          } /* Sender MAC (us) */
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[28U + i] = ip_mcu[i];           } /* Sender IP (us) */
        for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[32U + i] = mac_remote_host[i]; } /* Target MAC (requester) */
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[38U + i] = buf[28U + i];       } /* Target IP (requester) */

        tx_descriptor.status = (uint32_t)ETH_ARP_FRAME_LEN | ETH_TXDESC_LAST_BUF_Msk;

        internal_tx_restart_and_start();

        if (internal_tx_wait_complete("ARP Reply"))
        {
            rtt_console("\nARP Reply sent successfully!");
        }
    }
    else if ((buf[20U] == ETH_ARP_OPCODE_REPLY_HI) && (buf[21U] == ETH_ARP_OPCODE_REPLY_LO))
    {
        /* ARP Reply — check if the sender is our gateway */
        rtt_console("\nReceived ARP Reply from IP: ");
        rtt_console_number(buf[28U]); rtt_console(".");
        rtt_console_number(buf[29U]); rtt_console(".");
        rtt_console_number(buf[30U]); rtt_console(".");
        rtt_console_number(buf[31U]);

        for (uint32_t i = 0U; i < 4U; i++)
        {
            if (buf[28U + i] != ip_gateway[i]) { return; }
        }

        /* Store the gateway MAC address */
        for (uint32_t i = 0U; i < 6U; i++) { mac_gateway[i] = buf[22U + i]; }
        rtt_console("\nGateway MAC Address Resolved: ");
        rtt_console_hex((char *)mac_gateway, 6);

        if (client_state == CLIENT_STATE_ARP_SENT)
        {
            internal_initiate_tcp_connection();
        }
    }
    else { /* Ignore other ARP opcodes */ }
}

void ethernet_request_server_update(void)
{
    rtt_console("\nStarting Server Update Request...");

    bool hasGatewayMac = false;
    for (uint32_t i = 0U; i < 6U; i++)
    {
        if (mac_gateway[i] != 0U) { hasGatewayMac = true; }
    }

    if (!hasGatewayMac)
    {
        rtt_console("\nGateway MAC unknown. Sending ARP Request...");
        client_state = CLIENT_STATE_ARP_SENT;
        internal_send_arp_request_for_gateway();
    }
    else
    {
        internal_initiate_tcp_connection();
    }
}

static void internal_send_arp_request_for_gateway(void)
{
    // --- Ethernet header ---
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i]      = 0xFFU;     } /* Destination: broadcast */
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i + 6U] = mac_mcu[i]; }
    tx_buffer[12U] = (uint8_t)(ETH_ETHERTYPE_ARP >> 8U);
    tx_buffer[13U] = (uint8_t)(ETH_ETHERTYPE_ARP & 0xFFU);

    // --- ARP payload ---
    tx_buffer[14U] = 0x00U; tx_buffer[15U] = 0x01U; /* Hardware Type: Ethernet */
    tx_buffer[16U] = 0x08U; tx_buffer[17U] = 0x00U; /* Protocol Type: IPv4 */
    tx_buffer[18U] = 6U;
    tx_buffer[19U] = 4U;
    tx_buffer[20U] = ETH_ARP_OPCODE_REQUEST_HI;
    tx_buffer[21U] = ETH_ARP_OPCODE_REQUEST_LO;     /* Opcode: Request */
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[22U + i] = mac_mcu[i];    } /* Sender MAC */
    for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[28U + i] = ip_mcu[i];     } /* Sender IP */
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[32U + i] = 0x00U;        } /* Target MAC: unknown */
    for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[38U + i] = ip_gateway[i]; } /* Target IP: gateway */

    tx_descriptor.status = (uint32_t)ETH_ARP_FRAME_LEN | ETH_TXDESC_LAST_BUF_Msk;

    internal_tx_restart_and_start();

    if (internal_tx_wait_complete("ARP Request for Gateway"))
    {
        rtt_console("\nARP Request For Gateway packet sent successfully!");
    }
}

static void internal_initiate_tcp_connection(void)
{
    rtt_console("\nInitiating TCP Handshake...");
    client_state = CLIENT_STATE_SYN_SENT;

    for (uint32_t i = 0U; i < 6U; i++) { mac_remote_host[i] = mac_gateway[i];     }
    for (uint32_t i = 0U; i < 4U; i++) { ip_remote_host[i]  = ip_target_server[i];  }

    port_remote_host = 80U;
    port_mcu          = local_port++;  /* Cycle through ephemeral ports */

    seq_mcu         = millis;  /* Random-ish ISN based on uptime */
    seq_remote_host = 0U;

    internal_send_tcp_ack(ETH_TCP_FLAG_SYN);
}

static void internal_send_http_get_request(void)
{
    uint16_t payloadLen = 0U;
    while (http_request[payloadLen] != '\0') { payloadLen++; }

    uint16_t totalIpLen     = ETH_IP_HEADER_LEN_MIN + ETH_TCP_HEADER_LEN_BASE + payloadLen;
    uint16_t totalPacketLen = ETH_HEADER_LEN + totalIpLen;
    uint32_t tcpOffset      = ETH_HEADER_LEN + ETH_IP_HEADER_LEN_MIN;

    // --- Ethernet header ---
    internal_build_eth_header(mac_gateway, ETH_ETHERTYPE_IP);

    // --- IPv4 header ---
    internal_build_ipv4_header(totalIpLen, ETH_IP_PROTO_TCP, ip_mcu, ip_target_server);

    // --- TCP header ---
    tx_buffer[tcpOffset + ETH_TCP_OFF_SRC_PORT + 0U] = (uint8_t)(port_mcu >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SRC_PORT + 1U] = (uint8_t)(port_mcu & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DST_PORT + 0U] = (uint8_t)(port_remote_host >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DST_PORT + 1U] = (uint8_t)(port_remote_host & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 0U]      = (uint8_t)(seq_mcu >> 24U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 1U]      = (uint8_t)(seq_mcu >> 16U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 2U]      = (uint8_t)(seq_mcu >>  8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 3U]      = (uint8_t)(seq_mcu & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 0U]      = (uint8_t)(seq_remote_host >> 24U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 1U]      = (uint8_t)(seq_remote_host >> 16U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 2U]      = (uint8_t)(seq_remote_host >>  8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 3U]      = (uint8_t)(seq_remote_host & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DATA_OFFSET]    = (uint8_t)((ETH_TCP_HEADER_LEN_BASE / 4U) << 4U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_FLAGS]          = ETH_TCP_FLAG_PSH_ACK;
    tx_buffer[tcpOffset + ETH_TCP_OFF_WINDOW + 0U]    = (uint8_t)(ETH_TCP_WINDOW_SIZE >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_WINDOW + 1U]    = (uint8_t)(ETH_TCP_WINDOW_SIZE & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 0U]  = 0x00U;
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 1U]  = 0x00U;
    tx_buffer[tcpOffset + ETH_TCP_OFF_URGENT + 0U]    = 0x00U;
    tx_buffer[tcpOffset + ETH_TCP_OFF_URGENT + 1U]    = 0x00U;

    for (uint16_t i = 0U; i < payloadLen; i++)
    {
        tx_buffer[tcpOffset + ETH_TCP_HEADER_LEN_BASE + i] = (uint8_t)http_request[i];
    }

    tx_descriptor.status = (uint32_t)totalPacketLen | ETH_TXDESC_LAST_BUF_Msk;

    internal_tx_restart_and_start();

    if (internal_tx_wait_complete("HTTP GET"))
    {
        rtt_console("\nHTTP GET Request packet sent successfully!");
        seq_mcu += (uint32_t)payloadLen;
    }
}

static void internal_process_packet_icmp(uint8_t *buf)
{
    uint8_t  ipHdrLenVal         = buf[14U] & 0x0FU;
    uint16_t ipHeaderLengthBytes = (uint16_t)ipHdrLenVal * 4U;
    uint32_t icmpOffset          = (uint32_t)ETH_HEADER_LEN + (uint32_t)ipHeaderLengthBytes;

    uint8_t type = buf[icmpOffset];

    if (type == 0x00U) /* ICMP Echo Reply (Pong) */
    {
        rtt_console("\nReceived ICMP Echo Reply!");
        uint16_t receivedSeq = ((uint16_t)buf[icmpOffset + 6U] << 8U) |
                                (uint16_t)buf[icmpOffset + 7U];
        rtt_console(" Seq: ");
        rtt_console_number(receivedSeq);
    }
    else if (type == 0x08U) /* ICMP Echo Request (Ping) */
    {
        rtt_console("\nReceived ICMP Request. Sending Reply...");

        uint16_t totalIpLen   = ((uint16_t)buf[16U] << 8U) | (uint16_t)buf[17U];
        uint16_t totalFrameLen = ETH_HEADER_LEN + totalIpLen;

        if (totalFrameLen > ETH_TX_BUFFER_SIZE) { return; } /* Frame too large for TX buffer */

        // --- Ethernet header: swap MACs ---
        for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i]      = buf[6U + i]; } /* Dest = old source */
        for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i + 6U] = mac_mcu[i];   }
        tx_buffer[12U] = (uint8_t)(ETH_ETHERTYPE_IP >> 8U);
        tx_buffer[13U] = (uint8_t)(ETH_ETHERTYPE_IP & 0xFFU);

        // --- IPv4 header: copy, then swap IPs ---
        for (uint32_t i = 0U; i < ipHeaderLengthBytes; i++)
        {
            tx_buffer[ETH_HEADER_LEN + i] = buf[ETH_HEADER_LEN + i];
        }
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[26U + i] = ip_mcu[i];          } /* Source IP = us */
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[30U + i] = buf[26U + i];       } /* Dest IP = original source */

        tx_buffer[24U] = 0x00U; tx_buffer[25U] = 0x00U; /* Clear IP checksum for recalculation */

        uint16_t ipChk = internal_calculate_inet_checksum(&tx_buffer[ETH_HEADER_LEN], (uint16_t)ipHeaderLengthBytes);
        tx_buffer[24U] = (uint8_t)(ipChk >> 8U);
        tx_buffer[25U] = (uint8_t)(ipChk & 0xFFU);

        // --- ICMP: copy payload, then change Type to Echo Reply ---
        uint16_t icmpLen = totalIpLen - ipHeaderLengthBytes;
        for (uint32_t i = 0U; i < icmpLen; i++)
        {
            tx_buffer[icmpOffset + i] = buf[icmpOffset + i];
        }
        tx_buffer[icmpOffset]      = 0x00U; /* Type: Echo Reply */
        tx_buffer[icmpOffset + 1U] = 0x00U; /* Code: 0 */

        tx_buffer[icmpOffset + 2U] = 0x00U; /* Zero checksum before recalculation */
        tx_buffer[icmpOffset + 3U] = 0x00U;
        uint16_t icmpChk = internal_calculate_inet_checksum(&tx_buffer[icmpOffset], icmpLen);
        tx_buffer[icmpOffset + 2U] = (uint8_t)(icmpChk >> 8U);
        tx_buffer[icmpOffset + 3U] = (uint8_t)(icmpChk & 0xFFU);

        tx_descriptor.status = (uint32_t)totalFrameLen | ETH_TXDESC_LAST_BUF_Msk;

        internal_tx_restart_and_start();

        if (internal_tx_wait_complete("ICMP Reply"))
        {
            rtt_console("\nICMP Reply sent successfully!");
        }
    }
    else { /* Unknown ICMP type — ignore */ }
}

static uint16_t internal_calculate_inet_checksum(uint8_t *data, uint16_t length)
{
    uint32_t sum = 0U;

    /* Sum all 16-bit words; pad with a zero byte if length is odd */
    for (uint16_t i = 0U; i < length; i += 2U)
    {
        uint16_t word = ((uint16_t)data[i] << 8U) |
                        (((i + 1U) < length) ? (uint16_t)data[i + 1U] : 0U);
        sum += (uint32_t)word;
    }

    /* Fold the 32-bit accumulator into 16 bits */
    while ((sum >> 16U) != 0U)
    {
        sum = (sum & 0xFFFFU) + (sum >> 16U);
    }

    return (uint16_t)(~sum);
}