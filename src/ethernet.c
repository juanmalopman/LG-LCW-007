//
// DEPENDENCIES
//

#include <string.h>
#include "framework.h"
#include "secrets.h"
#include "http.h"
#include "wifi.h"
#include "ethernet.h"
#include "rtt.h"
#include "tick.h"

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
constexpr uint8_t  ETH_TCP_FLAG_FIN          = 0x01U;
constexpr uint8_t  ETH_TCP_FLAG_SYN          = 0x02U;
constexpr uint8_t  ETH_TCP_FLAG_RST          = 0x04U;
constexpr uint8_t  ETH_TCP_FLAG_PSH          = 0x08U;
constexpr uint8_t  ETH_TCP_FLAG_ACK          = 0x10U;
constexpr uint8_t  ETH_TCP_FLAG_SYN_ACK      = (ETH_TCP_FLAG_SYN | ETH_TCP_FLAG_ACK);
constexpr uint8_t  ETH_TCP_FLAG_FIN_ACK      = (ETH_TCP_FLAG_FIN | ETH_TCP_FLAG_ACK);
constexpr uint8_t  ETH_TCP_FLAG_RST_ACK      = (ETH_TCP_FLAG_RST | ETH_TCP_FLAG_ACK);
constexpr uint8_t  ETH_TCP_FLAG_PSH_ACK      = (ETH_TCP_FLAG_PSH | ETH_TCP_FLAG_ACK); /* PSH: the program at the other end gets the data at once */
constexpr uint8_t  ETH_TCP_FLAGS_Msk         = 0x3FU;   /* Without the two for congestion (ECN), which some systems add to a SYN */

/* Frame/header size constants */
constexpr uint16_t ETH_HEADER_LEN            = 14U;  /* Ethernet header length (bytes) */
constexpr uint16_t ETH_ARP_PAYLOAD_LEN       = 28U;  /* ARP payload length (bytes) */
constexpr uint16_t ETH_ARP_FRAME_LEN         = (ETH_HEADER_LEN + ETH_ARP_PAYLOAD_LEN); /* 42 bytes */
constexpr uint16_t ETH_IP_HEADER_LEN_MIN     = 20U;  /* Minimum IPv4 header length (bytes) */
constexpr uint16_t ETH_ICMP_HEADER_LEN       = 8U;   /* ICMP echo header length (bytes) */
constexpr uint16_t ETH_TCP_HEADER_LEN_BASE   = 20U;  /* TCP header without options (bytes) */
constexpr uint16_t ETH_TCP_HEADER_LEN_SYNOPT = 24U;  /* TCP header with MSS option appended (bytes) */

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

/* How long to wait for a received frame (ms). The main loop stands still meanwhile, and the A/C wants its acknowledgements soon */
constexpr uint32_t ETH_TIMEOUT_RX_MS         = 1U;

/* What a client doesn't acknowledge is sent again after this time (ms). Many systems take up to 200 ms to acknowledge, and the slowest ping took 74 */
constexpr uint32_t ETH_TCP_RETRY_MS          = 300U;

/* From its SYN to the end, a client has this long (ms). The A/C needs 2 s at most for a command, and the rest is for lost packets */
constexpr uint32_t ETH_TCP_LIFE_MS           = 10000U;

constexpr uint16_t ETH_TCP_WINDOW            = 1460U; /* How much a client can send before we acknowledge it (bytes). Nothing waits here, so it's always the same */
constexpr uint16_t ETH_TCP_SEGMENT_LEN       = 536U;  /* Most data in one packet (bytes). Every system has to accept IP packets of 576 (RFC 791), and 40 are headers */

//
// TYPES
//

/* The other end of a packet */
typedef struct
{
    uint8_t  mac[6U];
    uint8_t  ip[4U];
    uint16_t port; /* Only with TCP */
} remote_host_t;

/* In the order in which a client goes through them */
typedef enum
{
    CLIENT_NONE,
    CLIENT_CONNECTING, /* Its SYN has got our SYN-ACK, and we wait for its ACK */
    CLIENT_CONNECTED,  /* It sends its request, or waits for the answer */
    CLIENT_CLOSING,    /* The answer is on its way, and our FIN follows */
    CLIENT_CLOSED      /* It has everything from us, FIN included. Only its own FIN is missing */
} client_state_t;

/* The bytes of a connection are numbered, separately in each direction. These numbers are the "seq" ones */
typedef struct
{
    client_state_t state;
    remote_host_t  host;
    tick_timer_t   life_timer;               /* When it runs out, the client has to go */
    tick_timer_t   retry_timer;
    uint32_t       seq_first;                /* First byte of its data */
    uint32_t       seq_next;                 /* Next byte that has to come from it. Everything before has arrived */
    uint32_t       seq_mcu;                  /* Our first byte that it hasn't acknowledged */
    bool           has_finished;             /* Its FIN has arrived, so it won't send anything more */
    bool           needs_ack;                /* It has sent something, and no packet has gone out since then */
    uint16_t       window;                   /* How many bytes it has room for */
    uint16_t       in_flight;                /* How many of our bytes have been sent and not acknowledged. A SYN and a FIN count as one byte */
    uint16_t       data_length;              /* How much of data is in use */
    uint8_t        data[ethernet_data_size]; /* The answer. It stays here until it's acknowledged, in case it has to be sent again */
} client_t;

//
// GLOBAL VARIABLES
//

static uint8_t       tx_buffer[wifi_frame_size]; /* As big as the largest received frame, so every ping fits */

static remote_host_t remote_host             = {0}; /* Sender of the frame that's being processed */
static bool          ip_has_been_broadcasted = false;
static uint32_t      ip_header_len           = 0U;

static client_t      clients[ethernet_clients] = {0};
static uint32_t      seq_new_client            = 0U; /* Where our numbers start for the next client */

//
// FORWARD DECLARATIONS
//

static bool      internal_send_frame(uint16_t length, const char *context);
static void      internal_broadcast_static_ip(void);
static void      internal_process_packet_ip(const uint8_t *buf, uint16_t length);
static void      internal_process_packet_tcp(const uint8_t *buf, uint16_t length);
static void      internal_process_tcp_syn(client_t *client, uint32_t seq);
static void      internal_process_tcp_ack(client_t *client, uint32_t ack, uint16_t window);
static void      internal_process_tcp_data(client_t *client, uint32_t seq, bool hasFin, const uint8_t *data, uint16_t dataLength);
static client_t *internal_find_client(void);
static client_t *internal_get_place(void);
static void      internal_forget_client(client_t *client);
static void      internal_log_client(const char *text, const client_t *client);
static void      internal_send_unacknowledged(client_t *client, uint16_t first);
static void      internal_send_to_client(client_t *client, uint8_t flags, uint16_t first, uint16_t dataLength);
static void      internal_send_tcp(const remote_host_t *host, uint8_t flags, uint32_t seq, uint32_t ack,
                                   uint16_t window, const uint8_t *data, uint16_t dataLength);
static void      internal_process_packet_arp(const uint8_t *buf, uint16_t length);
static void      internal_process_packet_icmp(const uint8_t *buf, uint16_t length);
static uint16_t  internal_calculate_inet_checksum(uint32_t sum, const uint8_t *data, uint16_t length);
static uint16_t  internal_calculate_tcp_checksum(const uint8_t *frame, uint32_t tcpOffset, uint16_t tcpLen);
static void      internal_build_eth_header(const uint8_t *dst_mac, uint16_t ethertype);
static void      internal_build_ipv4_header(uint16_t total_ip_len, uint8_t protocol,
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
        for (uint32_t j = 0U; j < 6U; j++) { remote_host.mac[j] = buf[6U + j]; } /* Copy sender MAC */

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

    for (uint32_t j = 0U; j < 4U; j++) { remote_host.ip[j] = buf[14U + ETH_IP_OFF_SRC_IP + j]; } /* Sender IP */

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
    remote_host.port = ((uint16_t)buf[tcpOffset + ETH_TCP_OFF_SRC_PORT] << 8U) |
                        (uint16_t)buf[tcpOffset + ETH_TCP_OFF_SRC_PORT + 1U];

    uint32_t seq = ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 0U] << 24U) |
                   ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 1U] << 16U) |
                   ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 2U] <<  8U) |
                    (uint32_t)buf[tcpOffset + ETH_TCP_OFF_SEQ + 3U];

    uint32_t ack = ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_ACK + 0U] << 24U) |
                   ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_ACK + 1U] << 16U) |
                   ((uint32_t)buf[tcpOffset + ETH_TCP_OFF_ACK + 2U] <<  8U) |
                    (uint32_t)buf[tcpOffset + ETH_TCP_OFF_ACK + 3U];

    uint16_t window = ((uint16_t)buf[tcpOffset + ETH_TCP_OFF_WINDOW] << 8U) |
                       (uint16_t)buf[tcpOffset + ETH_TCP_OFF_WINDOW + 1U];

    /* Payload (data) */
    const uint8_t *data       = &buf[tcpOffset + tcpHeaderLength];
    uint16_t       dataLength = tcpLen - tcpHeaderLength;

    uint8_t   flags  = buf[tcpOffset + ETH_TCP_OFF_FLAGS] & ETH_TCP_FLAGS_Msk;
    bool      hasFin = ((flags & ETH_TCP_FLAG_FIN) != 0U);
    client_t *client = internal_find_client();

    if (flags == ETH_TCP_FLAG_SYN)
    {
        internal_process_tcp_syn(client, seq);
    }
    else if (client == nullptr)
    {
        /* Maybe it was a client until the module restarted, and it has to find out */
        if ((flags & ETH_TCP_FLAG_RST) == 0U)
        {
            rtt_console("\nTCP: Packet from somebody who isn't connected. Sending a RST.");
            internal_send_tcp(&remote_host, ETH_TCP_FLAG_RST_ACK, ack, seq + dataLength, 0U, nullptr, 0U);
        }
    }
    else if ((flags & ETH_TCP_FLAG_RST) != 0U)
    {
        if (seq == client->seq_next)
        {
            internal_log_client("cuts the connection.", client);
            internal_forget_client(client);
        }
        else { internal_send_to_client(client, ETH_TCP_FLAG_ACK, client->in_flight, 0U); } /* Too old or too new. If it's meant, it comes again with the number of this ACK */
    }
    else if ((flags & ETH_TCP_FLAG_ACK) != 0U)
    {
        internal_process_tcp_ack(client, ack, window);

        if (client->state >= CLIENT_CONNECTED)
        {
            internal_process_tcp_data(client, seq, hasFin, data, dataLength);
        }
    }
    else { /* Every packet after the SYN has an ACK. Ignore the others */ }
}

/*
 * Somebody wants to connect. client is the one with the same address and port, if there is one.
 */
static void internal_process_tcp_syn(client_t *client, uint32_t seq)
{
    if ((client != nullptr) && ((seq + 1U) == client->seq_first))
    {
        /* The same SYN again, because our answer is late or got lost */
        if (client->state == CLIENT_CONNECTING) { internal_send_unacknowledged(client, 0U); }
        else { internal_send_to_client(client, ETH_TCP_FLAG_ACK, client->in_flight, 0U); }
        return;
    }

    if (client == nullptr) { client = internal_get_place(); }

    *client             = (client_t){0};
    client->state       = CLIENT_CONNECTING;
    client->host        = remote_host;
    client->seq_first   = seq + 1U; /* The SYN counts as one byte */
    client->seq_next    = client->seq_first;
    client->seq_mcu     = seq_new_client;
    seq_new_client     += ethernet_data_size + 2U; /* A SYN, the longest answer and a FIN. The next client can't use these numbers again */
    tick_timer_start(&client->life_timer, ETH_TCP_LIFE_MS);

    http_open((uint8_t)(client - clients));
    internal_send_unacknowledged(client, 0U);
}

/*
 * Every packet of a client says which of our bytes it has, and how many more it has room for.
 */
static void internal_process_tcp_ack(client_t *client, uint32_t ack, uint16_t window)
{
    uint32_t acknowledged = ack - client->seq_mcu; /* An old packet makes it huge */
    if (acknowledged > client->in_flight) { return; }

    client->window = window;

    if (acknowledged > 0U)
    {
        client->seq_mcu   += acknowledged;
        client->in_flight -= (uint16_t)acknowledged;
        tick_timer_start(&client->retry_timer, ETH_TCP_RETRY_MS); /* The rest gets its full time again */

        if (client->state == CLIENT_CONNECTING)
        {
            client->state = CLIENT_CONNECTED;
            internal_log_client("is connected.", client);
        }
        else if (client->data_length > 0U)
        {
            client->data_length -= (uint16_t)acknowledged;
            memmove(client->data, &client->data[acknowledged], client->data_length);
        }
        else
        {
            client->state = CLIENT_CLOSED; /* That was our FIN */
            if (client->has_finished) { internal_forget_client(client); }
            return;
        }
    }

    internal_send_unacknowledged(client, client->in_flight); /* If something had to wait, it may be its turn now */
}

/*
 * Pass the new bytes of a client to http.c and acknowledge them.
 */
static void internal_process_tcp_data(client_t *client, uint32_t seq, bool hasFin, const uint8_t *data, uint16_t dataLength)
{
    uint32_t known = client->seq_next - seq; /* How many of these bytes have come before. If the ones before are missing, it's huge */

    if ((known == 0U) && (dataLength == 0U) && !hasFin) { return; } /* Just an ACK, which needs no answer */

    client->needs_ack = true;

    if (!client->has_finished && (known <= dataLength))
    {
        uint16_t newLength = dataLength - (uint16_t)known;
        client->seq_next  += newLength;

        if (hasFin)
        {
            client->seq_next++; /* The FIN counts as one byte */
            client->has_finished = true;
        }

        /* After the answer, nobody needs what still comes */
        if (client->state == CLIENT_CONNECTED) { http_receive((uint8_t)(client - clients), &data[known], newLength, hasFin); }
    }

    if (client->needs_ack) { internal_send_to_client(client, ETH_TCP_FLAG_ACK, client->in_flight, 0U); }

    if ((client->state == CLIENT_CLOSED) && client->has_finished) { internal_forget_client(client); }
}

/*
 * Send again what the clients don't acknowledge, and drop the ones that take too long.
 */
void ethernet_check_clients(void)
{
    for (uint32_t i = 0U; i < ethernet_clients; i++)
    {
        client_t *client = &clients[i];
        if (client->state == CLIENT_NONE) { continue; }

        if (!tick_timer_running(&client->life_timer))
        {
            internal_log_client("takes too long. Dropping it.", client);
            internal_send_to_client(client, ETH_TCP_FLAG_RST_ACK, client->in_flight, 0U);
            internal_forget_client(client);
        }
        else if ((client->in_flight > 0U) && !tick_timer_running(&client->retry_timer))
        {
            internal_log_client("doesn't answer. Sending it again.", client);
            internal_send_unacknowledged(client, 0U);
        }
        else { /* Nothing to do for this one */ }
    }
}

/*
 * True from the moment a client is connected until it gets its answer.
 */
bool ethernet_is_waiting(uint8_t number)
{
    return (clients[number].state == CLIENT_CONNECTED);
}

/*
 * Send a client its answer and close the connection. Without data, it only gets closed.
 */
void ethernet_answer(uint8_t number, const uint8_t *data, uint16_t length)
{
    client_t *client = &clients[number];
    if ((client->state != CLIENT_CONNECTED) || (length > sizeof(client->data))) { return; }

    if (length > 0U) { memcpy(client->data, data, length); }
    client->data_length = length;
    client->state       = CLIENT_CLOSING;
    internal_send_unacknowledged(client, 0U);
}

/*
 * Returns the client that the frame comes from, or nullptr if it's somebody else.
 */
static client_t *internal_find_client(void)
{
    for (uint32_t i = 0U; i < ethernet_clients; i++)
    {
        if ((clients[i].state != CLIENT_NONE)           &&
            (clients[i].host.port == remote_host.port) &&
            (memcmp(clients[i].host.ip, remote_host.ip, sizeof(remote_host.ip)) == 0))
        {
            return &clients[i];
        }
    }

    return nullptr;
}

/*
 * Returns a free place for a new client. If there's none, the client that came first has to go.
 */
static client_t *internal_get_place(void)
{
    client_t *oldest = &clients[0U];

    for (uint32_t i = 0U; i < ethernet_clients; i++)
    {
        if (clients[i].state == CLIENT_NONE) { return &clients[i]; }
        if ((int32_t)(clients[i].life_timer - oldest->life_timer) < 0) { oldest = &clients[i]; } /* Signed, so it's also right when the ticks roll over */
    }

    internal_log_client("has to leave for a new one.", oldest);
    internal_send_to_client(oldest, ETH_TCP_FLAG_RST_ACK, oldest->in_flight, 0U);
    internal_forget_client(oldest);

    return oldest;
}

static void internal_forget_client(client_t *client)
{
    client->state = CLIENT_NONE;
}

static void internal_log_client(const char *text, const client_t *client)
{
    rtt_console("\nTCP: ");
    for (uint32_t i = 0U; i < 4U; i++)
    {
        rtt_console_number(client->host.ip[i]);
        rtt_console((i < 3U) ? "." : ":");
    }
    rtt_console_number(client->host.port);
    rtt_console(" ");
    rtt_console(text);
}

/*
 * Send a client our SYN, our data or our FIN, in that order. Each one waits until the one before is acknowledged.
 * first is the byte to start from: client->in_flight for what's new, 0 for everything that isn't acknowledged.
 */
static void internal_send_unacknowledged(client_t *client, uint16_t first)
{
    if (first == 0U) { tick_timer_start(&client->retry_timer, ETH_TCP_RETRY_MS); }

    if (client->data_length > 0U)
    {
        /* Without room at the other end, one byte goes out anyway. The answer to it says when there's room again */
        uint16_t end = (client->window > 0U) ? client->window : 1U;
        if (end > client->data_length) { end = client->data_length; }

        while (first < end)
        {
            uint16_t length = end - first;
            if (length > ETH_TCP_SEGMENT_LEN) { length = ETH_TCP_SEGMENT_LEN; }

            internal_send_to_client(client, ETH_TCP_FLAG_PSH_ACK, first, length);
            first += length;
        }
        if (end > client->in_flight) { client->in_flight = end; }
    }
    else if (((client->state == CLIENT_CONNECTING) || (client->state == CLIENT_CLOSING)) && (first == 0U))
    {
        internal_send_to_client(client, (client->state == CLIENT_CONNECTING) ? ETH_TCP_FLAG_SYN_ACK : ETH_TCP_FLAG_FIN_ACK, 0U, 0U);
        client->in_flight = 1U; /* Both count as one byte */
    }
    else { /* Nothing to send */ }
}

/*
 * Send a client one packet, with dataLength bytes of its answer from first on.
 */
static void internal_send_to_client(client_t *client, uint8_t flags, uint16_t first, uint16_t dataLength)
{
    client->needs_ack = false; /* Every packet has one */

    internal_send_tcp(&client->host, flags, client->seq_mcu + first, client->seq_next, ETH_TCP_WINDOW, &client->data[first], dataLength);
}

static void internal_send_tcp(const remote_host_t *host, uint8_t flags, uint32_t seq, uint32_t ack,
                              uint16_t window, const uint8_t *data, uint16_t dataLength)
{
    // --- Ethernet header (14 bytes) ---
    internal_build_eth_header(host->mac, ETH_ETHERTYPE_IP);

    // --- IPv4 header (20 bytes) ---
    bool     hasSyn       = ((flags & ETH_TCP_FLAG_SYN) != 0U);
    uint16_t tcpHeaderLen = hasSyn ? ETH_TCP_HEADER_LEN_SYNOPT : ETH_TCP_HEADER_LEN_BASE;
    uint16_t tcpLen       = tcpHeaderLen + dataLength;
    uint16_t ipTotalLen   = ETH_IP_HEADER_LEN_MIN + tcpLen;
    uint32_t tcpOffset    = ETH_HEADER_LEN + ETH_IP_HEADER_LEN_MIN;

    internal_build_ipv4_header(ipTotalLen, ETH_IP_PROTO_TCP, ip_mcu, host->ip);

    // --- TCP header ---
    tx_buffer[tcpOffset + ETH_TCP_OFF_SRC_PORT + 0U] = (uint8_t)(port_mcu >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SRC_PORT + 1U] = (uint8_t)(port_mcu & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DST_PORT + 0U] = (uint8_t)(host->port >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DST_PORT + 1U] = (uint8_t)(host->port & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 0U]      = (uint8_t)(seq >> 24U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 1U]      = (uint8_t)(seq >> 16U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 2U]      = (uint8_t)(seq >>  8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_SEQ + 3U]      = (uint8_t)(seq & 0xFFU);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 0U]      = (uint8_t)(ack >> 24U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 1U]      = (uint8_t)(ack >> 16U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 2U]      = (uint8_t)(ack >>  8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_ACK + 3U]      = (uint8_t)(ack & 0xFFU);

    /* Data Offset: number of 32-bit words in the TCP header */
    uint8_t headerWords = (uint8_t)(tcpHeaderLen / 4U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_DATA_OFFSET]    = (uint8_t)(headerWords << 4U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_FLAGS]          = flags;
    tx_buffer[tcpOffset + ETH_TCP_OFF_WINDOW + 0U]    = (uint8_t)(window >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_WINDOW + 1U]    = (uint8_t)(window & 0xFFU);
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

    // --- Payload (data) ---
    for (uint32_t i = 0U; i < dataLength; i++) { tx_buffer[tcpOffset + tcpHeaderLen + i] = data[i]; }

    uint16_t tcpChk = internal_calculate_tcp_checksum(tx_buffer, tcpOffset, tcpLen);
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 0U]  = (uint8_t)(tcpChk >> 8U);
    tx_buffer[tcpOffset + ETH_TCP_OFF_CHECKSUM + 1U]  = (uint8_t)(tcpChk & 0xFFU);

    internal_send_frame(ETH_HEADER_LEN + ipTotalLen, "TCP");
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
        internal_build_eth_header(remote_host.mac, ETH_ETHERTYPE_ARP);

        // --- ARP payload ---
        tx_buffer[14U] = 0x00U; tx_buffer[15U] = 0x01U; /* Hardware Type: Ethernet */
        tx_buffer[16U] = 0x08U; tx_buffer[17U] = 0x00U; /* Protocol Type: IPv4 */
        tx_buffer[18U] = 6U;                             /* Hardware Address Length */
        tx_buffer[19U] = 4U;                             /* Protocol Address Length */
        tx_buffer[20U] = ETH_ARP_OPCODE_REPLY_HI;
        tx_buffer[21U] = ETH_ARP_OPCODE_REPLY_LO;       /* Opcode: Reply */
        for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[22U + i] = wifi_mac[i];         } /* Sender MAC (us) */
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[28U + i] = ip_mcu[i];           } /* Sender IP (us) */
        for (uint32_t i = 0U; i < 6U; i++) { tx_buffer[32U + i] = remote_host.mac[i]; } /* Target MAC (requester) */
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
        internal_build_eth_header(remote_host.mac, ETH_ETHERTYPE_IP);

        // --- IPv4 header: copy, then swap IPs ---
        for (uint32_t i = 0U; i < ip_header_len; i++)
        {
            tx_buffer[ETH_HEADER_LEN + i] = buf[ETH_HEADER_LEN + i];
        }
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[26U + i] = ip_mcu[i];         } /* Source IP = us */
        for (uint32_t i = 0U; i < 4U; i++) { tx_buffer[30U + i] = remote_host.ip[i]; } /* Dest IP = original source */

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
