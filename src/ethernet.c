//
// DEPENDENCIES
//

#include "framework.h"
#include "secrets.h"
#include "wifi.h"
#include "ethernet.h"
#include "rtt.h"

//
// CONSTANTS
//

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
constexpr uint8_t  ETH_TCP_FLAG_SYN_ACK      = (ETH_TCP_FLAG_SYN | ETH_TCP_FLAG_ACK);
constexpr uint8_t  ETH_TCP_FLAG_FIN_ACK      = (ETH_TCP_FLAG_FIN | ETH_TCP_FLAG_ACK);
constexpr uint8_t  ETH_TCP_FLAGS_Msk         = 0x3FU;   /* Without the two for congestion (ECN), which some systems add to a SYN */

/* Frame/header size constants */
constexpr uint16_t ETH_HEADER_LEN            = 14U;  /* Ethernet header length (bytes) */
constexpr uint16_t ETH_ARP_PAYLOAD_LEN       = 28U;  /* ARP payload length (bytes) */
constexpr uint16_t ETH_ARP_FRAME_LEN         = (ETH_HEADER_LEN + ETH_ARP_PAYLOAD_LEN); /* 42 bytes */
constexpr uint16_t ETH_IP_HEADER_LEN_MIN     = 20U;  /* Minimum IPv4 header length (bytes) */
constexpr uint16_t ETH_ICMP_HEADER_LEN       = 8U;   /* ICMP echo header length (bytes) */
constexpr uint16_t ETH_TCP_HEADER_LEN_BASE   = 20U;  /* TCP header without options (bytes) */
constexpr uint16_t ETH_TCP_HEADER_LEN_SYNOPT = 24U;  /* TCP header with MSS option appended (bytes) */
constexpr uint16_t ETH_TCP_WINDOW_SIZE       = 0x7210U; /* Advertised TCP window size (29200 bytes) */

/* IP fragmentation mask — More Fragments flag + Fragment Offset */
constexpr uint16_t ETH_IP_FRAG_Msk           = 0x3FFFU;

/* IPv4 header field byte offsets (relative to start of IP header) */
constexpr uint16_t ETH_IP_OFF_TOTAL_LEN      = 2U;  /* Length of header + payload */
constexpr uint16_t ETH_IP_OFF_FRAG           = 6U;  /* Flags + Fragment Offset */
constexpr uint16_t ETH_IP_OFF_PROTOCOL       = 9U;  /* Protocol number */
constexpr uint16_t ETH_IP_OFF_SRC_IP         = 12U; /* Source IP address, followed by the destination one */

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

/* How long to wait for a received frame (ms). The main loop stands still meanwhile */
constexpr uint32_t ETH_TIMEOUT_RX_MS         = 10U;

//
// GLOBAL VARIABLES
//

static uint8_t  tx_buffer[wifi_frame_size]; /* As big as the largest received frame, so every ping fits */

static uint32_t seq_mcu                 = 0U;
static uint8_t  mac_remote_host[6U]     = {0U};
static uint8_t  ip_remote_host[4U]      = {0U};
static uint16_t port_remote_host        = 0U;
static uint32_t seq_remote_host         = 0U;
static bool     ip_has_been_broadcasted = false;
static uint32_t ip_header_len           = 0U;

//
// FORWARD DECLARATIONS
//

static bool     internal_send_frame(uint16_t length, const char *context);
static void     internal_broadcast_static_ip(void);
static void     internal_process_packet_ip(const uint8_t *buf, uint16_t length);
static void     internal_process_packet_tcp(const uint8_t *buf, uint16_t length);
static void     internal_send_tcp_ack(uint8_t flags);
static void     internal_process_packet_arp(const uint8_t *buf, uint16_t length);
static void     internal_process_packet_icmp(const uint8_t *buf, uint16_t length);
static uint16_t internal_calculate_inet_checksum(uint32_t sum, const uint8_t *data, uint16_t length);
static uint16_t internal_calculate_tcp_checksum(const uint8_t *frame, uint32_t tcpOffset, uint16_t tcpLen);
static void     internal_build_eth_header(const uint8_t *dst_mac, uint16_t ethertype);
static void     internal_build_ipv4_header(uint16_t total_ip_len, uint8_t protocol,
                                            const uint8_t *src_ip, const uint8_t *dst_ip);

//
// FUNCTIONS
//

/*
 * Send the first bytes of tx_buffer through the Wi-Fi.
 * Returns true on success, false if the Wi-Fi library doesn't take the frame.
 */
static bool internal_send_frame(uint16_t length, const char *context)
{
    bool result = wifi_send(tx_buffer, length);

    if (!result)
    {
        rtt_console("\nError: The Wi-Fi didn't take this frame: ");
        rtt_console(context);
    }

    return result;
}

/*
 * Write the 14-byte Ethernet header into tx_buffer[0..13].
 * Copies dst_mac into bytes 0..5, wifi_mac into bytes 6..11, and writes ethertype
 * big-endian into bytes 12..13.
 */
static void internal_build_eth_header(const uint8_t *dst_mac, uint16_t ethertype)
{
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i]      = dst_mac[i];  }
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i + 6U] = wifi_mac[i]; }
    tx_buffer[12U] = (uint8_t)(ethertype >> 8U);
    tx_buffer[13U] = (uint8_t)(ethertype & 0xFFU);
}

/*
 * Write a minimal IPv4 header (IHL=5, no options) into tx_buffer[14..33].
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
    tx_buffer[24U] = 0x00U; tx_buffer[25U] = 0x00U;                 /* Zero checksum before calculation */
    for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[26U + i] = src_ip[i]; } /* Source IP */
    for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[30U + i] = dst_ip[i]; } /* Destination IP */

    uint16_t ipChk = internal_calculate_inet_checksum(0U, &tx_buffer[ETH_HEADER_LEN], ETH_IP_HEADER_LEN_MIN);
    tx_buffer[24U] = (uint8_t)(ipChk >> 8U);
    tx_buffer[25U] = (uint8_t)(ipChk & 0xFFU);
}

/*
 * Broadcast our IP once after each join.
 */
void ethernet_check_link(void)
{
    if (!wifi_is_joined())
    {
        ip_has_been_broadcasted = false;
    }
    else if (!ip_has_been_broadcasted)
    {
        internal_broadcast_static_ip();
        ip_has_been_broadcasted = true; /* One try is enough: whoever misses it asks for our MAC with an ARP request */
    }
}

static void internal_broadcast_static_ip(void)
{
    // --- Ethernet header (14 bytes) ---
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i]       = 0xFFU; }      /* Destination: broadcast */
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i + 6U]  = wifi_mac[i]; } /* Source: our MAC */
    tx_buffer[12U] = (uint8_t)(ETH_ETHERTYPE_ARP >> 8U);
    tx_buffer[13U] = (uint8_t)(ETH_ETHERTYPE_ARP & 0xFFU);

    // --- ARP payload (28 bytes) — Gratuitous ARP Request ---
    tx_buffer[14U] = 0x00U; tx_buffer[15U] = 0x01U; /* Hardware Type: Ethernet */
    tx_buffer[16U] = 0x08U; tx_buffer[17U] = 0x00U; /* Protocol Type: IPv4 */
    tx_buffer[18U] = 6U;                             /* Hardware Address Length */
    tx_buffer[19U] = 4U;                             /* Protocol Address Length */
    tx_buffer[20U] = ETH_ARP_OPCODE_REQUEST_HI;
    tx_buffer[21U] = ETH_ARP_OPCODE_REQUEST_LO;     /* Opcode: Request */
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i + 22U] = wifi_mac[i]; } /* Sender MAC */
    for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[i + 28U] = ip_mcu[i];  } /* Sender IP */
    for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[i + 32U] = 0x00U;     } /* Target MAC: don't care */
    for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[i + 38U] = ip_mcu[i];  } /* Target IP: our IP → gARP */

    if (internal_send_frame(ETH_ARP_FRAME_LEN, "gARP"))
    {
        rtt_console("\ngARP packet sent successfully!");
    }
}

/*
 * Wait a moment for a received frame and answer it.
 */
void ethernet_process_frame(void)
{
    const wifi_frame_t *frame = wifi_receive(ETH_TIMEOUT_RX_MS);
    if (frame == nullptr) { return; } /* Nothing received */

    const uint8_t *buf = frame->data;

    if (frame->length >= ETH_HEADER_LEN)
    {
        // ============================================================
        // Process Ethernet header — dispatch by EtherType
        // ============================================================
        for (uint32_t j = 0U; j < 6U; j++) { mac_remote_host[j] = buf[6U + j]; } /* Copy sender MAC */

        uint16_t etherType = ((uint16_t)buf[12U] << 8U) | (uint16_t)buf[13U];

        if (etherType == ETH_ETHERTYPE_IP)
        {
            internal_process_packet_ip(buf, frame->length);
        }
        else if (etherType == ETH_ETHERTYPE_ARP)
        {
            internal_process_packet_arp(buf, frame->length);
        }
        else { /* Ignore the others, like IPv6. A Wi-Fi network is full of them */ }
    }

    wifi_release(frame); /* Release buffer back to the Wi-Fi */
}

static void internal_process_packet_ip(const uint8_t *buf, uint16_t length)
{
    if (length < (ETH_HEADER_LEN + ETH_IP_HEADER_LEN_MIN))
    {
        rtt_console("\nThe IP packet is too short! Dropping packet.");
        return;
    }

    /* Check IP version nibble (upper 4 bits of byte 14) */
    if ((buf[14U] >> 4U) != ETH_IP_VERSION4)
    {
        rtt_console("\nThe IP packet is not IPv4!");
        return;
    }

    /* IP Header Length = lower nibble × 4 */
    ip_header_len = (uint32_t)(buf[14U] & 0x0FU) * 4U;

    /* Total IP length (bytes 2:3 of IP header) */
    uint16_t totalIpLength = ((uint16_t)buf[ETH_HEADER_LEN + ETH_IP_OFF_TOTAL_LEN] << 8U) |
                              (uint16_t)buf[ETH_HEADER_LEN + ETH_IP_OFF_TOTAL_LEN + 1U];

    // ============================================================
    // SAFETY CHECK: Lengths
    // The sender writes them, so they can be wrong. The header has to fit
    // in the packet, and the packet in the frame that was received.
    // ============================================================
    if ((ip_header_len < ETH_IP_HEADER_LEN_MIN) ||
        (totalIpLength < ip_header_len)         ||
        (totalIpLength > (length - ETH_HEADER_LEN)))
    {
        rtt_console("\nThe IP packet has wrong lengths. Dropping packet.");
        return;
    }

    length = ETH_HEADER_LEN + totalIpLength; /* Short frames can have padding after the packet */

    if (internal_calculate_inet_checksum(0U, &buf[ETH_HEADER_LEN], (uint16_t)ip_header_len) != 0U)
    {
        rtt_console("\nThe IP packet has a wrong checksum. Dropping packet.");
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

    for (uint32_t j = 0U; j < 4U; j++) { ip_remote_host[j] = buf[14U + ETH_IP_OFF_SRC_IP + j]; } /* Sender IP */

    uint8_t protocol = buf[14U + ETH_IP_OFF_PROTOCOL];

    if (protocol == ETH_IP_PROTO_TCP)
    {
        internal_process_packet_tcp(buf, length);
    }
    else if (protocol == ETH_IP_PROTO_ICMP)
    {
        internal_process_packet_icmp(buf, length);
    }
    else
    {
        rtt_console("\nThe protocol is not TCP nor ICMP!");
    }
}

/* length is where the IP packet ends in buf. Same in internal_process_packet_icmp() */
static void internal_process_packet_tcp(const uint8_t *buf, uint16_t length)
{
    uint32_t tcpOffset = ETH_HEADER_LEN + ip_header_len;
    uint16_t tcpLen    = (uint16_t)(length - tcpOffset); /* Header + payload */

    if (tcpLen < ETH_TCP_HEADER_LEN_BASE)
    {
        rtt_console("\nThe TCP packet is too short! Dropping packet.");
        return;
    }

    /* TCP header length = high nibble of byte 12, expressed as 32-bit words × 4 */
    uint8_t tcpHeaderLength = (buf[tcpOffset + ETH_TCP_OFF_DATA_OFFSET] >> 4U) * 4U;

    if ((tcpHeaderLength < ETH_TCP_HEADER_LEN_BASE) || (tcpHeaderLength > tcpLen))
    {
        rtt_console("\nThe TCP packet has a wrong header length. Dropping packet.");
        return;
    }

    if (internal_calculate_tcp_checksum(buf, tcpOffset, tcpLen) != 0U)
    {
        rtt_console("\nThe TCP packet has a wrong checksum. Dropping packet.");
        return;
    }

    /* Destination port (our port) — carried in bytes 2:3 of the TCP header */
    uint16_t portDestination = ((uint16_t)buf[tcpOffset + ETH_TCP_OFF_DST_PORT] << 8U) |
                                (uint16_t)buf[tcpOffset + ETH_TCP_OFF_DST_PORT + 1U];

    if (portDestination != port_mcu)
    {
        rtt_console("\nTCP packet for a port that isn't ours: ");
        rtt_console_number(portDestination);
        return;
    }

    /* Source port (remote host) — bytes 0:1 of the TCP header */
    port_remote_host = ((uint16_t)buf[tcpOffset + ETH_TCP_OFF_SRC_PORT] << 8U) |
                        (uint16_t)buf[tcpOffset + ETH_TCP_OFF_SRC_PORT + 1U];

    seq_remote_host = ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 0U] << 24U) |
                      ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 1U] << 16U) |
                      ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 2U] <<  8U) |
                       (uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 3U];

    /* Payload (data) length */
    uint16_t tcpPayloadLength = tcpLen - tcpHeaderLength;

    uint8_t flags = buf[tcpOffset + ETH_TCP_OFF_FLAGS] & ETH_TCP_FLAGS_Msk;

    if (flags == ETH_TCP_FLAG_SYN)
    {
        rtt_console("\nTCP packet is a SYN request!");
        seq_remote_host++; /* Acknowledge the SYN flag byte */
        internal_send_tcp_ack(ETH_TCP_FLAG_SYN_ACK);
    }
    else if (tcpPayloadLength > 0U)
    {
        rtt_console("\nTCP packet contains Payload (Data)!");

        /* TODO: Pass it to the A/C. Until then it's only acknowledged */
        seq_remote_host += (uint32_t)tcpPayloadLength;

        /* If FIN was also set, reply with FIN-ACK */
        uint8_t replyFlags = ETH_TCP_FLAG_ACK;
        if ((flags & ETH_TCP_FLAG_FIN) != 0U)
        {
            seq_remote_host++;
            replyFlags = ETH_TCP_FLAG_FIN_ACK;
        }

        internal_send_tcp_ack(replyFlags);
    }
    else if (flags == ETH_TCP_FLAG_ACK)
    {
        rtt_console("\nTCP packet is a pure ACK!");
    }
    else if (flags == ETH_TCP_FLAG_FIN_ACK)
    {
        rtt_console("\nTCP packet is a FIN-ACK request!");
        seq_remote_host++;
        internal_send_tcp_ack(ETH_TCP_FLAG_FIN_ACK); /* We close our side too */
    }
    else
    {
        rtt_console("\nUnknown TCP packet!");
    }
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
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 0U]  = 0x00U; /* Zero checksum before calculation */
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 1U]  = 0x00U;
    tx_buffer[tcpOffset + ETH_TCP_OFF_URGENT + 0U]    = 0x00U; /* Urgent Pointer */
    tx_buffer[tcpOffset + ETH_TCP_OFF_URGENT + 1U]    = 0x00U;

    /* Append MSS option when SYN is set — negotiates max segment size */
    if (hasSyn)
    {
        uint16_t mss = (uint16_t)(wifi_frame_size - ETH_HEADER_LEN -
                                  ETH_IP_HEADER_LEN_MIN - ETH_TCP_HEADER_LEN_BASE);
        tx_buffer[tcpOffset + 20U] = 0x02U;                      /* Kind: MSS */
        tx_buffer[tcpOffset + 21U] = 0x04U;                      /* Length: 4 bytes */
        tx_buffer[tcpOffset + 22U] = (uint8_t)(mss >> 8U);
        tx_buffer[tcpOffset + 23U] = (uint8_t)(mss & 0xFFU);
    }

    uint16_t tcpChk = internal_calculate_tcp_checksum(tx_buffer, tcpOffset, tcpLen);
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 0U]  = (uint8_t)(tcpChk >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 1U]  = (uint8_t)(tcpChk & 0xFFU);

    if (internal_send_frame(ETH_HEADER_LEN + ipTotalLen, "TCP ACK"))
    {
        rtt_console("\nSome sort of TCP frame (ACK, SYN-ACK, FIN-ACK) sent successfully!");
    }
}

static void internal_process_packet_arp(const uint8_t *buf, uint16_t length)
{
    /* The offsets below need the whole payload, with a MAC of 6 bytes and an IP of 4 */
    if ((length < ETH_ARP_FRAME_LEN) || (buf[18U] != 6U) || (buf[19U] != 4U))
    {
        rtt_console("\nThe ARP packet has wrong lengths. Dropping packet.");
        return;
    }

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
        for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[22U + i] = wifi_mac[i];         } /* Sender MAC (us) */
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[28U + i] = ip_mcu[i];           } /* Sender IP (us) */
        for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[32U + i] = mac_remote_host[i]; } /* Target MAC (requester) */
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[38U + i] = buf[28U + i];       } /* Target IP (requester) */

        if (internal_send_frame(ETH_ARP_FRAME_LEN, "ARP Reply"))
        {
            rtt_console("\nARP Reply sent successfully!");
        }
    }
    else { /* Ignore other ARP opcodes */ }
}

static void internal_process_packet_icmp(const uint8_t *buf, uint16_t length)
{
    uint32_t icmpOffset = ETH_HEADER_LEN + ip_header_len;
    uint16_t icmpLen    = (uint16_t)(length - icmpOffset); /* Header + payload */

    if (icmpLen < ETH_ICMP_HEADER_LEN)
    {
        rtt_console("\nThe ICMP packet is too short! Dropping packet.");
        return;
    }

    if (internal_calculate_inet_checksum(0U, &buf[icmpOffset], icmpLen) != 0U)
    {
        rtt_console("\nThe ICMP packet has a wrong checksum. Dropping packet.");
        return;
    }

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

        // --- Ethernet header: swap MACs ---
        internal_build_eth_header(mac_remote_host, ETH_ETHERTYPE_IP);

        // --- IPv4 header: copy, then swap IPs ---
        for (uint32_t i = 0U; i < ip_header_len; i++)
        {
            tx_buffer[ETH_HEADER_LEN + i] = buf[ETH_HEADER_LEN + i];
        }
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[26U + i] = ip_mcu[i];         } /* Source IP = us */
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[30U + i] = ip_remote_host[i]; } /* Dest IP = original source */

        tx_buffer[24U] = 0x00U; tx_buffer[25U] = 0x00U; /* Clear IP checksum for recalculation */

        uint16_t ipChk = internal_calculate_inet_checksum(0U, &tx_buffer[ETH_HEADER_LEN], (uint16_t)ip_header_len);
        tx_buffer[24U] = (uint8_t)(ipChk >> 8U);
        tx_buffer[25U] = (uint8_t)(ipChk & 0xFFU);

        // --- ICMP: copy payload, then change Type to Echo Reply ---
        for (uint32_t i = 0U; i < icmpLen; i++)
        {
            tx_buffer[icmpOffset + i] = buf[icmpOffset + i];
        }
        tx_buffer[icmpOffset]      = 0x00U; /* Type: Echo Reply */
        tx_buffer[icmpOffset + 1U] = 0x00U; /* Code: 0 */

        tx_buffer[icmpOffset + 2U] = 0x00U; /* Zero checksum before recalculation */
        tx_buffer[icmpOffset + 3U] = 0x00U;
        uint16_t icmpChk = internal_calculate_inet_checksum(0U, &tx_buffer[icmpOffset], icmpLen);
        tx_buffer[icmpOffset + 2U] = (uint8_t)(icmpChk >> 8U);
        tx_buffer[icmpOffset + 3U] = (uint8_t)(icmpChk & 0xFFU);

        if (internal_send_frame(length, "ICMP Reply"))
        {
            rtt_console("\nICMP Reply sent successfully!");
        }
    }
    else { /* Unknown ICMP type — ignore */ }
}

/*
 * Checksum of IP, ICMP and TCP. sum is where the sum starts from, 0 for IP and ICMP.
 * If the data already contains its checksum, the result is 0 when everything is right.
 */
static uint16_t internal_calculate_inet_checksum(uint32_t sum, const uint8_t *data, uint16_t length)
{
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

/*
 * TCP also sums a pseudo header: both IPs, the protocol and the length of the TCP packet.
 * frame is a whole Ethernet frame, the IPs are taken from its IP header.
 */
static uint16_t internal_calculate_tcp_checksum(const uint8_t *frame, uint32_t tcpOffset, uint16_t tcpLen)
{
    const uint8_t *ips = &frame[ETH_HEADER_LEN + ETH_IP_OFF_SRC_IP]; /* 4 bytes of source, 4 of destination */

    uint32_t sum = (uint32_t)ETH_IP_PROTO_TCP + (uint32_t)tcpLen;
    for (uint32_t i = 0U; i < 8U; i += 2U)
    {
        sum += ((uint32_t)ips[i] << 8U) | (uint32_t)ips[i + 1U];
    }

    return internal_calculate_inet_checksum(sum, &frame[tcpOffset], tcpLen);
}
