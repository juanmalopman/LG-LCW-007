
//
// DEPENDENCIES
//

#include <string.h>
#include "framework.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "osdep_service.h"
#include "skbuff.h"
#include "wifi/wifi_util.h"
#include "wifi/wifi_ind.h"
#include "critical_section.h"
#include "rtt.h"
#include "secrets.h"
#include "tick.h"
#include "wifi.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint8_t wifi_frames = 8U; /* How many received frames can wait for the main task. */
constexpr uint32_t wifi_join_timeout = 20000U; /* In ms. The same as RTW_JOIN_TIMEOUT in Realtek's wifi_conf.c. */

constexpr uint16_t wifi_ssid_length = sizeof(wifi_ssid) - 1U; /* Without the \0 at the end. */
constexpr uint16_t wifi_password_length = sizeof(wifi_password) - 1U;

static_assert(wifi_ssid_length >= 1U && wifi_ssid_length <= IW_ESSID_MAX_SIZE, "wifi_ssid needs 1 to 32 characters.");
static_assert(wifi_password_length >= 8U && wifi_password_length <= 64U, "wifi_password needs 8 to 63 characters, or a key of 64 hexadecimal digits.");

//
// REALTEK'S FUNCTIONS
//

// Part of lwip_intf.h. That header would bring all of lwIP in, so the ones I need are declared here.
unsigned char rltk_wlan_check_isup(int idx);
void rltk_wlan_tx_inc(int idx);
void rltk_wlan_tx_dec(int idx);
struct sk_buff* rltk_wlan_get_recv_skb(int idx);
struct sk_buff* rltk_wlan_alloc_skb(unsigned int total_len);
void rltk_wlan_send_skb(int idx, struct sk_buff* skb);

// The library calls these five, and it's up to us to write them.
void rltk_wlan_set_netif_info(int idx_wlan, void* dev, unsigned char* dev_addr);
int netif_is_valid_IP(int idx, unsigned char* ip_dest);
void netif_rx(int idx, unsigned int len);
void netif_pre_sleep_processing(void);
void netif_post_sleep_processing(void);

//
// GLOBAL VARIABLES
//

uint8_t wifi_mac[6] = {};

static wifi_frame_t frames[wifi_frames];
static QueueHandle_t frames_free = nullptr; /* Positions in frames[] that netif_rx() can fill. */
static QueueHandle_t frames_received = nullptr; /* Positions in frames[] that wait for the main task. */

static volatile bool link_is_up = false; /* Written by the library's events. */
static bool joined = false; /* The same, but as the main task saw it last. */
static tick_timer_t join_timer = 0;
static int join_progress = 0; /* The highest rltk_wlan_get_link_status() during a join. */

//
// FORWARD DECLARATIONS
//

static void internal_start_join(void);
static void internal_log_joined(void);
static void internal_log_join_failure(void);
static void internal_event_link_up(char* buf, int buf_len, int flags, void* user_data);
static void internal_event_link_down(char* buf, int buf_len, int flags, void* user_data);

//
// FUNCTIONS
//

// Starts the radio and the first join. Returns false if the radio doesn't start.
bool wifi_setup(void)
{
	rtt_console("\nWi-Fi: Starting...");

	// Before the library, because it delivers frames as soon as it can.
	frames_free = xQueueCreate(wifi_frames, sizeof(uint8_t));
	frames_received = xQueueCreate(wifi_frames, sizeof(uint8_t));
	if (frames_free == nullptr || frames_received == nullptr)
	{
		rtt_console("\nWi-Fi: No memory left for the queues.");
		return false;
	}
	for (uint8_t i = 0; i < wifi_frames; i++) { xQueueSend(frames_free, &i, 0); }

	init_event_callback_list();
	wifi_reg_event_handler(WIFI_EVENT_FOURWAY_HANDSHAKE_DONE, internal_event_link_up, nullptr);
	wifi_reg_event_handler(WIFI_EVENT_DISCONNECT, internal_event_link_down, nullptr);

	if (rltk_wlan_init(WLAN0_IDX, RTW_MODE_STA) < 0 || rltk_wlan_start(WLAN0_IDX) < 0)
	{
		rtt_console("\nWi-Fi: The radio didn't start.");
		return false;
	}

	// The program at the other end has to answer within about 0.3 s, so the radio always stays on.
	wext_disable_powersave(WLAN0_NAME);

	rtt_console("\nWi-Fi: MAC ");
	rtt_console_hex(wifi_mac, sizeof(wifi_mac));

	internal_start_join();
	return true;
}

// Follows the join, and starts a new one if it fails or if the network is lost later.
void wifi_check_link(void)
{
	if (link_is_up)
	{
		if (!joined)
		{
			joined = true;
			internal_log_joined();
		}
		return;
	}

	if (joined)
	{
		joined = false;
		rtt_console("\nWi-Fi: Network lost.");
		internal_start_join();
		return;
	}

	// Still joining. The library forgets how far it got when it gives up, so take note while it tries.
	int progress = rltk_wlan_get_link_status();
	if (progress > join_progress) { join_progress = progress; }

	if (!tick_timer_running(&join_timer))
	{
		internal_log_join_failure();
		internal_start_join();
	}
}

bool wifi_is_joined(void)
{
	return joined;
}

// The library does it in the background: this function returns before it has finished.
static void internal_start_join(void)
{
	rtt_console("\nWi-Fi: Joining the network...");

	// WPA2 and nothing else. The functions that WPA3 needs are empty, see wifi_stubs.c.
	wext_set_auth_param(WLAN0_NAME, IW_AUTH_80211_AUTH_ALG, IW_AUTH_ALG_OPEN_SYSTEM);
	wext_set_key_ext(WLAN0_NAME, IW_ENCODE_ALG_CCMP, nullptr, 0, 0, nullptr, 0, nullptr, 0); /* CCMP is the AES encryption of WPA2. */
	wext_set_passphrase(WLAN0_NAME, (const uint8_t*)wifi_password, wifi_password_length);
	rltk_wlan_set_wpa_mode(WLAN0_NAME, WPA2_ONLY_MODE);

	wext_set_ssid(WLAN0_NAME, (const uint8_t*)wifi_ssid, wifi_ssid_length); /* This one starts the join. If something is left of an old connection, it closes it first. */

	join_progress = INT32_MIN;
	tick_timer_start(&join_timer, wifi_join_timeout);
}

static void internal_log_joined(void)
{
	rtt_console("\nWi-Fi: Joined! IP ");
	for (uint8_t i = 0; i < sizeof(ip_mcu); i++)
	{
		if (i != 0) { rtt_console("."); }
		rtt_console_number(ip_mcu[i]);
	}
	rtt_console(", port ");
	rtt_console_number(port_mcu);
}

// The numbers are the ones of rltk_wlan_get_link_status(), see wlan_intf.h.
static void internal_log_join_failure(void)
{
	rtt_console("\nWi-Fi: Couldn't join. ");

	switch (join_progress)
	{
		case -1: rtt_console("The password is probably wrong."); break;
		case -2: rtt_console("The network refused to associate."); break;
		case -3: rtt_console("The network refused to authenticate."); break;
		case -4: rtt_console("The network was found, but it doesn't answer."); break;
		default: rtt_console("No 2.4 GHz network with that name was found."); break; /* Some modules only look at channels 1 to 11, their eFuses decide it. */
	}
}

// The library calls these two from its own tasks. They only take note, wifi_check_link() does the rest.
static void internal_event_link_up(char* buf, int buf_len, int flags, void* user_data)
{
	(void)buf; (void)buf_len; (void)flags; (void)user_data;
	link_is_up = true;
}

static void internal_event_link_down(char* buf, int buf_len, int flags, void* user_data)
{
	(void)buf; (void)buf_len; (void)flags; (void)user_data;
	link_is_up = false;
}

// Returns false if the library doesn't take the frame. True doesn't mean that somebody has received it.
bool wifi_send(const uint8_t* frame, uint16_t length)
{
	// The library counts who is sending, so that it doesn't switch itself off meanwhile.
	critical_section_enter();
	bool is_up = (rltk_wlan_check_isup(WLAN0_IDX) != 0);
	if (is_up) { rltk_wlan_tx_inc(WLAN0_IDX); }
	critical_section_leave();

	if (!is_up) { return false; }

	struct sk_buff* skb = rltk_wlan_alloc_skb(length);
	if (skb != nullptr)
	{
		memcpy(skb->tail, frame, length);
		skb_put(skb, length);
		rltk_wlan_send_skb(WLAN0_IDX, skb); /* The library frees the skb. */
	}

	critical_section_enter();
	rltk_wlan_tx_dec(WLAN0_IDX);
	critical_section_leave();

	return (skb != nullptr);
}

// Waits up to wait_ms for a frame, or returns nullptr. Give the frame back with wifi_release().
const wifi_frame_t* wifi_receive(uint32_t wait_ms)
{
	uint8_t position;
	if (xQueueReceive(frames_received, &position, wait_ms) != pdTRUE) { return nullptr; } /* 1 tick is 1 ms, see tick.c. */

	return &frames[position];
}

void wifi_release(const wifi_frame_t* frame)
{
	uint8_t position = (uint8_t)(frame - frames);
	xQueueSend(frames_free, &position, 0);
}

// The library's task calls it for each received frame, and frees its own copy right after.
// It has to be quick, so the frame is only queued here. The main task does the rest.
void netif_rx(int idx, unsigned int len)
{
	(void)idx; /* There's only one Wi-Fi interface. */

	if (len > wifi_frame_size)
	{
		rtt_console("\nWi-Fi: Received a frame that's too long. Dropping it.");
		return;
	}

	uint8_t position;
	if (xQueueReceive(frames_free, &position, 0) != pdTRUE)
	{
		rtt_console("\nWi-Fi: The queue of received frames is full. Dropping one.");
		return;
	}

	memcpy(frames[position].data, rltk_wlan_get_recv_skb(WLAN0_IDX)->data, len);
	frames[position].length = (uint16_t)len;
	xQueueSend(frames_received, &position, 0);
}

// The library asks for each received IP packet if it's for us, and drops the ones that aren't.
int netif_is_valid_IP(int idx, unsigned char* ip_dest)
{
	(void)idx;
	return (memcmp(ip_dest, ip_mcu, sizeof(ip_mcu)) == 0);
}

// The library tells us the MAC address of the module while it starts.
void rltk_wlan_set_netif_info(int idx_wlan, void* dev, unsigned char* dev_addr)
{
	(void)idx_wlan; (void)dev;
	memcpy(wifi_mac, dev_addr, sizeof(wifi_mac));
}

// The chip never sleeps, so there's nothing to do.
void netif_pre_sleep_processing(void) { }
void netif_post_sleep_processing(void) { }
