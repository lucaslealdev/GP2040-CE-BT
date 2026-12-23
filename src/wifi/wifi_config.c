// Web configuration over Wi-Fi. SPDX-License-Identifier: MIT
//
// Connects the CYW43 radio to the lwIP instance that rndis.c owns. That instance
// may only be used from the Core0 loop, while the radio driver runs in interrupts,
// so the driver callbacks below only copy data and the loop does the rest.

#include "wifi/wifi_config.h"

#include <string.h>

#include <hardware/sync.h>
#include <pico/cyw43_arch.h>
#include <pico/time.h>

#include "lwip/apps/mdns.h"
#include "lwip/dhcp.h"
#include "lwip/etharp.h"
#include "lwip/igmp.h"
#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "netif/ethernet.h"
#include "rndis.h"

#define RX_QUEUE_LENGTH 8
#define RX_FRAME_SIZE 1600

#define MAX_AUTH_FAILURES 3
#define JOIN_TIMEOUT_MS 20000
#define JOIN_FAILURE_SETTLE_MS 2000  // the driver may still recover after reporting a failure
#define AUTH_RETRY_MS 1000
#define RETRY_MS 10000

#define LED_CONNECTING_MS 500
#define LED_ERROR_MS 100

#define IDLE_TIMEOUT_MS (5 * 60 * 1000)

typedef enum {
    PHASE_OFF,
    PHASE_JOINING,
    PHASE_LINKED,
    PHASE_WAITING,  // until the next attempt
    PHASE_STOPPED,  // no more attempts until the next boot
} phase_t;

// Written by the driver callbacks, read by the loop.
static struct {
    uint16_t len;
    uint8_t data[RX_FRAME_SIZE];
} rx_queue[RX_QUEUE_LENGTH];
static volatile uint32_t rx_head;  // frames ever written
static volatile uint32_t rx_tail;  // frames ever read
static volatile bool link_up;
static volatile uint32_t link_down_count;

// Everything below is only touched from the loop, except address, which is only read elsewhere.
static bool radio_ready;
static struct netif wifi_netif;
static struct dhcp wifi_dhcp;
static char ssid[33];
static char password[65];

static phase_t phase = PHASE_OFF;
static wifi_config_error_t last_error = WIFI_CONFIG_ERROR_NONE;
static uint32_t phase_started_ms;
static uint32_t retry_delay_ms;
static uint32_t handled_link_down_count;
static uint32_t auth_failures;
static bool join_failing;
static bool join_bad_auth;
static uint32_t join_failing_ms;
static bool use_wpa3;
static bool was_linked;
static volatile uint32_t address;

static bool led_on;
static uint32_t led_changed_ms;

static bool idle_enabled = true;
static uint32_t last_activity_ms;

static uint32_t now_ms(void) {
    return to_ms_since_boot(get_absolute_time());
}

// ---- Driver callbacks. They run in an interrupt or with the driver lock held,
// possibly before wifi_config_start(). No lwIP calls here.

void cyw43_cb_process_ethernet(void* cb_data, int itf, size_t len, const uint8_t* buf) {
    (void)cb_data;
    const uint32_t head = rx_head;
    if (itf != CYW43_ITF_STA || len > RX_FRAME_SIZE || head - rx_tail >= RX_QUEUE_LENGTH)
        return;
    rx_queue[head % RX_QUEUE_LENGTH].len = len;
    memcpy(rx_queue[head % RX_QUEUE_LENGTH].data, buf, len);
    __dmb();
    rx_head = head + 1;
}

void cyw43_cb_tcpip_set_link_up(cyw43_t* self, int itf) {
    (void)self;
    if (itf == CYW43_ITF_STA)
        link_up = true;
}

void cyw43_cb_tcpip_set_link_down(cyw43_t* self, int itf) {
    (void)self;
    if (itf == CYW43_ITF_STA) {
        link_up = false;
        link_down_count++;
    }
}

// ---- Network interface

static err_t wifi_linkoutput(struct netif* netif, struct pbuf* p) {
    (void)netif;
    if (!link_up)
        return ERR_IF;
    return cyw43_send_ethernet(&cyw43_state, CYW43_ITF_STA, p->tot_len, p, true) ? ERR_IF : ERR_OK;
}

// Without this the radio drops multicast, and mDNS would never see a query.
static err_t wifi_igmp_mac_filter(struct netif* netif, const ip4_addr_t* group, enum netif_mac_filter_action action) {
    (void)netif;
    uint8_t mac[] = {0x01, 0x00, 0x5e, ip4_addr2(group) & 0x7F, ip4_addr3(group), ip4_addr4(group)};
    return cyw43_wifi_update_multicast_filter(&cyw43_state, mac, action == NETIF_ADD_MAC_FILTER) ? ERR_IF : ERR_OK;
}

static err_t wifi_netif_init(struct netif* netif) {
    netif->name[0] = 'w';
    netif->name[1] = '0';
    netif->mtu = 1500;
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET | NETIF_FLAG_IGMP;
    netif->output = etharp_output;
    netif->linkoutput = wifi_linkoutput;
    cyw43_wifi_get_mac(&cyw43_state, CYW43_ITF_STA, netif->hwaddr);
    netif->hwaddr_len = ETH_HWADDR_LEN;
    netif_set_igmp_mac_filter(netif, wifi_igmp_mac_filter);
    return ERR_OK;
}

// The DHCP and DNS servers in rndis.c listen on every interface but are only for
// the USB host. They must never answer on the user's network.
static bool is_for_usb_servers(const uint8_t* frame, size_t len) {
    const size_t ip = SIZEOF_ETH_HDR;
    if (len < ip + 20 || frame[12] != 0x08 || frame[13] != 0x00 || frame[ip + 9] != IP_PROTO_UDP)
        return false;
    const bool first_fragment = (frame[ip + 6] & 0x1F) == 0 && frame[ip + 7] == 0;
    const size_t udp = ip + (frame[ip] & 0x0F) * 4;
    if (!first_fragment || len < udp + 4)
        return false;
    const uint16_t port = (frame[udp + 2] << 8) | frame[udp + 3];
    return port == 67 || port == 53;
}

static void process_rx_queue(void) {
    for (int i = 0; i < RX_QUEUE_LENGTH && rx_tail != rx_head; i++) {
        __dmb();
        const uint32_t tail = rx_tail;
        const uint8_t* frame = rx_queue[tail % RX_QUEUE_LENGTH].data;
        const uint16_t len = rx_queue[tail % RX_QUEUE_LENGTH].len;

        struct pbuf* p = NULL;
        if (phase == PHASE_LINKED && !is_for_usb_servers(frame, len)) {
            p = pbuf_alloc(PBUF_RAW, len, PBUF_POOL);
            if (p != NULL)
                pbuf_take(p, frame, len);
        }
        __dmb();
        rx_tail = tail + 1;

        if (p != NULL && wifi_netif.input(p, &wifi_netif) != ERR_OK)
            pbuf_free(p);
    }
}

// ---- Connection

static void set_phase(phase_t next) {
    phase = next;
    phase_started_ms = now_ms();
}

static void retry_later(wifi_config_error_t error, uint32_t delay_ms) {
    last_error = error;
    retry_delay_ms = delay_ms;
    set_phase(PHASE_WAITING);
}

static void join(void) {
    join_failing = false;
    join_bad_auth = false;
    handled_link_down_count = link_down_count;

    const uint32_t auth = use_wpa3 ? CYW43_AUTH_WPA3_WPA2_AES_PSK : CYW43_AUTH_WPA2_MIXED_PSK;
    if (cyw43_arch_wifi_connect_async(ssid, password[0] ? password : NULL, auth) != 0)
        retry_later(WIFI_CONFIG_ERROR_FAILED, RETRY_MS);
    else
        set_phase(PHASE_JOINING);
}

static void on_join_failed(wifi_config_error_t error) {
    // A network that only takes WPA3 may show up as any kind of failure.
    use_wpa3 = !use_wpa3;

    if (error != WIFI_CONFIG_ERROR_AUTH || was_linked) {
        retry_later(error, RETRY_MS);
    } else if (++auth_failures < MAX_AUTH_FAILURES) {
        retry_later(error, AUTH_RETRY_MS);
    } else {
        last_error = error;
        set_phase(PHASE_STOPPED);
    }
}

static void check_join(void) {
    const uint32_t now = now_ms();
    const int status = cyw43_wifi_link_status(&cyw43_state, CYW43_ITF_STA);

    if (status == CYW43_LINK_JOIN) {
        join_failing = false;
        if (now - phase_started_ms >= JOIN_TIMEOUT_MS)
            on_join_failed(WIFI_CONFIG_ERROR_FAILED);
        return;
    }

    // A rejected password shows as BADAUTH, then as DOWN once disassociated.
    if (status == CYW43_LINK_BADAUTH || status == CYW43_LINK_DOWN)
        join_bad_auth = true;
    if (!join_failing) {
        join_failing = true;
        join_failing_ms = now;
    }
    if (now - join_failing_ms < JOIN_FAILURE_SETTLE_MS)
        return;

    if (join_bad_auth)
        on_join_failed(WIFI_CONFIG_ERROR_AUTH);
    else
        on_join_failed(status == CYW43_LINK_NONET ? WIFI_CONFIG_ERROR_NOT_FOUND : WIFI_CONFIG_ERROR_FAILED);
}

static void on_link_up(void) {
    handled_link_down_count = link_down_count;
    was_linked = true;
    auth_failures = 0;
    last_error = WIFI_CONFIG_ERROR_NONE;
    set_phase(PHASE_LINKED);
    netif_set_link_up(&wifi_netif);
    dhcp_start(&wifi_netif);
}

static void drop_link(void) {
    address = 0;
    netif_set_default(rndis_get_netif());
    dhcp_release_and_stop(&wifi_netif);
    netif_set_link_down(&wifi_netif);
}

static bool overlaps_usb_network(void) {
    const struct netif* usb = rndis_get_netif();
    const uint32_t mask = ip4_addr_get_u32(netif_ip4_netmask(&wifi_netif)) & ip4_addr_get_u32(netif_ip4_netmask(usb));
    return ((ip4_addr_get_u32(netif_ip4_addr(&wifi_netif)) ^ ip4_addr_get_u32(netif_ip4_addr(usb))) & mask) == 0;
}

static void check_link(void) {
    if (!link_up || link_down_count != handled_link_down_count) {
        drop_link();
        retry_later(WIFI_CONFIG_ERROR_LOST, RETRY_MS);
        return;
    }

    const uint32_t ip = ip4_addr_get_u32(netif_ip4_addr(&wifi_netif));
    if (ip == address)
        return;

    if (ip != 0 && overlaps_usb_network()) {
        drop_link();
        cyw43_wifi_leave(&cyw43_state, CYW43_ITF_STA);
        last_error = WIFI_CONFIG_ERROR_SUBNET;
        set_phase(PHASE_STOPPED);
        return;
    }

    address = ip;
    if (ip != 0) {
        netif_set_default(&wifi_netif);
        mdns_resp_restart(&wifi_netif);
    }
}

static wifi_config_state_t get_state(void) {
    switch (phase) {
        case PHASE_JOINING:
            return WIFI_CONFIG_STATE_CONNECTING;
        case PHASE_LINKED:
            return address != 0 ? WIFI_CONFIG_STATE_CONNECTED : WIFI_CONFIG_STATE_CONNECTING;
        case PHASE_WAITING:
        case PHASE_STOPPED:
            return WIFI_CONFIG_STATE_ERROR;
        default:
            return WIFI_CONFIG_STATE_OFF;
    }
}

static void update_led(void) {
    const wifi_config_state_t state = get_state();
    const uint32_t now = now_ms();
    bool on = true;

    if (state != WIFI_CONFIG_STATE_CONNECTED) {
        const uint32_t period = state == WIFI_CONFIG_STATE_ERROR ? LED_ERROR_MS : LED_CONNECTING_MS;
        if (now - led_changed_ms < period)
            return;
        on = !led_on;
    }
    if (on == led_on)
        return;
    led_on = on;
    led_changed_ms = now;
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on);
}

// ---- Public interface

bool wifi_config_init(void) {
    if (cyw43_arch_init() != 0) {
        last_error = WIFI_CONFIG_ERROR_RADIO;
        return false;
    }

    cyw43_arch_enable_sta_mode();
    if ((cyw43_state.itf_state & (1 << CYW43_ITF_STA)) == 0) {  // it does not report errors
        cyw43_arch_deinit();
        last_error = WIFI_CONFIG_ERROR_RADIO;
        return false;
    }
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);
    radio_ready = true;
    return true;
}

void wifi_config_start(const char* network, const char* key, const char* hostname) {
    if (!radio_ready)
        return;

    strncpy(ssid, network, sizeof(ssid) - 1);
    strncpy(password, key, sizeof(password) - 1);

    netif_add(&wifi_netif, IP4_ADDR_ANY4, IP4_ADDR_ANY4, IP4_ADDR_ANY4, NULL, wifi_netif_init, ethernet_input);
    netif_set_hostname(&wifi_netif, hostname);
    dhcp_set_struct(&wifi_netif, &wifi_dhcp);
    netif_set_up(&wifi_netif);
    mdns_resp_add_netif(&wifi_netif, hostname);

    last_activity_ms = now_ms();
    join();
}

void wifi_config_task(void) {
    if (phase == PHASE_OFF)
        return;

    switch (phase) {
        case PHASE_JOINING:
        case PHASE_WAITING:
            if (link_up)  // the radio may also reconnect by itself while waiting
                on_link_up();
            else if (phase == PHASE_JOINING)
                check_join();
            else if (now_ms() - phase_started_ms >= retry_delay_ms)
                join();
            break;
        case PHASE_LINKED:
            check_link();
            break;
        default:
            break;
    }

    process_rx_queue();
    update_led();
}

void wifi_config_get_status(wifi_config_status_t* out) {
    memset(out, 0, sizeof(*out));
    out->state = get_state();
    out->error = last_error;
    if (!radio_ready)
        return;

    const uint32_t ip = address;
    memcpy(out->ip, &ip, sizeof(out->ip));
    cyw43_wifi_get_mac(&cyw43_state, CYW43_ITF_STA, out->mac);
    if (phase == PHASE_LINKED && cyw43_wifi_get_rssi(&cyw43_state, &out->rssi) != 0)
        out->rssi = 0;
}

uint32_t wifi_config_get_ip(void) {
    return address;
}

void wifi_config_note_activity(void) {
    last_activity_ms = now_ms();
}

void wifi_config_disable_idle_timeout(void) {
    idle_enabled = false;
}

bool wifi_config_idle_timeout_reached(void) {
    if (!idle_enabled || phase == PHASE_OFF || now_ms() - last_activity_ms < IDLE_TIMEOUT_MS)
        return false;
    idle_enabled = false;
    return true;
}
