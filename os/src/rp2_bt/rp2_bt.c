#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/uhid.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#include "btstack.h"
#include "btstack_link_key_db_fs.h"
#include "btstack_run_loop_posix.h"
#include "classic/a2dp_source.h"
#include "classic/avdtp.h"
#include "classic/avdtp_source.h"
#include "classic/btstack_sbc.h"
#include "classic/btstack_sbc_bluedroid.h"
#include "classic/hid_host.h"
#include "classic/sdp_server.h"

#define MAX_SCAN_DEVS 24
#define MAX_HID_DESC  1024
#define AUDIO_TICK_MS 20

typedef struct {
    bd_addr_t addr;
    uint32_t cod;
    char name[48];
    int named;
    int type;
} ScanDev;

static int g_stp_fd = -1;
static btstack_data_source_t g_stp_ds;
static void (*g_pkt_handler)(uint8_t packet_type, uint8_t *packet, uint16_t size) = NULL;
static uint8_t g_rx_buf[HCI_INCOMING_PRE_BUFFER_SIZE + HCI_ACL_PAYLOAD_SIZE + 16];

static int g_cmd_fd = -1;
static btstack_data_source_t g_cmd_ds;
static btstack_packet_callback_registration_t g_hci_cb;

static ScanDev g_devs[MAX_SCAN_DEVS];
static int g_dev_cnt = 0;
static int g_scanning = 0;
static int g_bt_ready = 0;
static char g_status_line[32] = "STARTING";
static char g_detail_line[64] = "Initializing MT6625L radio";

static uint8_t g_hid_desc_storage[MAX_HID_DESC];
static uint16_t g_hid_cid = 0;
static int g_uhid_fd = -1;
static char g_hid_name[48] = "";

static uint8_t g_a2dp_sdp[150];
static uint8_t g_sbc_cap[4] = {
    (AVDTP_SBC_44100 << 4) | AVDTP_SBC_STEREO | AVDTP_SBC_JOINT_STEREO,
    0xFF,
    2,
    53
};
static uint8_t g_sbc_cfg[4];
static uint16_t g_a2dp_cid = 0;
static uint8_t g_local_seid = 0;
static int g_a2dp_streaming = 0;
static int g_a2dp_can_send = 0;
static char g_a2dp_name[48] = "";
static int g_pcm_fd = -1;
static btstack_timer_source_t g_aud_timer;
static const btstack_sbc_encoder_t *g_sbc_enc = NULL;
static btstack_sbc_encoder_bluedroid_t g_sbc_state;
static uint8_t g_sbc_buf[1024];
static int g_sbc_len = 0;
static int g_sbc_max_payload = 600;
static uint32_t g_rtp_ts = 0;
static int g_sample_rate = 44100;

static void write_state(const char *st, const char *detail) {
    if (st) snprintf(g_status_line, sizeof(g_status_line), "%s", st);
    if (detail) snprintf(g_detail_line, sizeof(g_detail_line), "%s", detail);
    FILE *f = fopen("/tmp/rp2_bt_state.tmp", "w");
    if (!f) return;
    fprintf(f, "%s\n%s\n", g_status_line, g_detail_line);
    fclose(f);
    rename("/tmp/rp2_bt_state.tmp", "/tmp/rp2_bt_state");
}

static void write_scan_list(void) {
    FILE *f = fopen("/tmp/rp2_bt_scan.tmp", "w");
    if (!f) return;
    for (int i = 0; i < g_dev_cnt; i++) {
        const char *tp = (g_devs[i].type == 1) ? "AUDIO" : (g_devs[i].type == 2 ? "GAMEPAD" : "DEVICE");
        fprintf(f, "%s|%s|%s\n", bd_addr_to_str(g_devs[i].addr), tp,
                g_devs[i].name[0] ? g_devs[i].name : bd_addr_to_str(g_devs[i].addr));
    }
    fclose(f);
    rename("/tmp/rp2_bt_scan.tmp", "/tmp/rp2_bt_scan");
}

static int classify_cod(uint32_t cod) {
    uint32_t major = (cod >> 8) & 0x1F;
    if (major == 4) return 1;
    if (major == 5) return 2;
    return 0;
}

static void stpbt_process(btstack_data_source_t *ds, btstack_data_source_callback_type_t cb_type) {
    (void)ds;
    if (cb_type != DATA_SOURCE_CALLBACK_READ || g_stp_fd < 0) return;
    uint8_t *buf = g_rx_buf + HCI_INCOMING_PRE_BUFFER_SIZE;
    ssize_t r = read(g_stp_fd, buf, HCI_ACL_PAYLOAD_SIZE + 8);
    if (r > 1 && g_pkt_handler) {
        g_pkt_handler(buf[0], buf + 1, (uint16_t)(r - 1));
    }
}

static void stpbt_init(const void *cfg) { (void)cfg; }

static int stpbt_open(void) {
    if (access("/dev/stpbt", R_OK | W_OK) != 0) {
        mknod("/dev/stpbt", S_IFCHR | 0666, makedev(192, 0));
    }
    for (int i = 0; i < 15; i++) {
        g_stp_fd = open("/dev/stpbt", O_RDWR | O_NONBLOCK);
        if (g_stp_fd >= 0) break;
        usleep(500000);
    }
    if (g_stp_fd < 0) {
        write_state("ERROR", "Cannot open /dev/stpbt");
        return -1;
    }
    btstack_run_loop_set_data_source_fd(&g_stp_ds, g_stp_fd);
    btstack_run_loop_set_data_source_handler(&g_stp_ds, stpbt_process);
    btstack_run_loop_enable_data_source_callbacks(&g_stp_ds, DATA_SOURCE_CALLBACK_READ);
    btstack_run_loop_add_data_source(&g_stp_ds);
    return 0;
}

static int stpbt_close(void) {
    if (g_stp_fd >= 0) {
        btstack_run_loop_remove_data_source(&g_stp_ds);
        close(g_stp_fd);
        g_stp_fd = -1;
    }
    return 0;
}

static void stpbt_register_handler(void (*handler)(uint8_t, uint8_t *, uint16_t)) {
    g_pkt_handler = handler;
}

static int stpbt_can_send(uint8_t packet_type) {
    (void)packet_type;
    return g_stp_fd >= 0;
}

static int stpbt_send(uint8_t packet_type, uint8_t *packet, int size) {
    if (g_stp_fd < 0 || size <= 0 || size > HCI_ACL_PAYLOAD_SIZE + 4) return -1;
    uint8_t tx[HCI_ACL_PAYLOAD_SIZE + 8];
    tx[0] = packet_type;
    memcpy(tx + 1, packet, (size_t)size);
    ssize_t w = write(g_stp_fd, tx, (size_t)(size + 1));
    if (w < 0) return -1;
    static const uint8_t done_evt[2] = { HCI_EVENT_TRANSPORT_PACKET_SENT, 0 };
    if (g_pkt_handler) g_pkt_handler(HCI_EVENT_PACKET, (uint8_t *)done_evt, 2);
    return 0;
}

static const hci_transport_t STPBT_TRANSPORT = {
    "stpbt",
    stpbt_init,
    stpbt_open,
    stpbt_close,
    stpbt_register_handler,
    stpbt_can_send,
    stpbt_send,
    NULL,
    NULL,
    NULL
};

static void close_uhid(void) {
    if (g_uhid_fd >= 0) {
        struct uhid_event ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = UHID_DESTROY;
        (void)write(g_uhid_fd, &ev, sizeof(ev));
        close(g_uhid_fd);
        g_uhid_fd = -1;
    }
}

static void setup_uhid(const char *name, const uint8_t *desc, uint16_t desc_len) {
    close_uhid();
    g_uhid_fd = open("/dev/uhid", O_RDWR | O_NONBLOCK);
    if (g_uhid_fd < 0 || !desc || desc_len == 0 || desc_len > HID_MAX_DESCRIPTOR_SIZE) return;
    struct uhid_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = UHID_CREATE2;
    snprintf((char *)ev.u.create2.name, sizeof(ev.u.create2.name), "%s", name && name[0] ? name : "BT Gamepad");
    memcpy(ev.u.create2.rd_data, desc, desc_len);
    ev.u.create2.rd_size = desc_len;
    ev.u.create2.bus = BUS_BLUETOOTH;
    ev.u.create2.vendor = 0x054c;
    ev.u.create2.product = 0x09cc;
    (void)write(g_uhid_fd, &ev, sizeof(ev));
}

static void send_uhid_report(const uint8_t *report, uint16_t len) {
    if (g_uhid_fd < 0 || !report || len == 0 || len > UHID_DATA_MAX) return;
    struct uhid_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = UHID_INPUT2;
    ev.u.input2.size = len;
    memcpy(ev.u.input2.data, report, len);
    (void)write(g_uhid_fd, &ev, sizeof(ev));
}

static void stop_a2dp_audio(void) {
    btstack_run_loop_remove_timer(&g_aud_timer);
    if (g_pcm_fd >= 0) { close(g_pcm_fd); g_pcm_fd = -1; }
    unlink("/tmp/rp2_bt_audio");
    g_a2dp_streaming = 0;
    g_a2dp_can_send = 0;
    g_sbc_len = 0;
}

static void a2dp_send_media(void) {
    if (!g_sbc_enc || g_sbc_len <= 0) return;
    int flen = g_sbc_enc->sbc_buffer_length(&g_sbc_state);
    if (flen <= 0) return;
    uint8_t nframes = (uint8_t)(g_sbc_len / flen);
    if (nframes == 0) return;
    g_sbc_buf[0] = nframes;
    a2dp_source_stream_send_media_payload_rtp(g_a2dp_cid, g_local_seid, 0, g_rtp_ts, g_sbc_buf, (uint32_t)(g_sbc_len + 1));
    g_rtp_ts += (uint32_t)(nframes * g_sbc_enc->num_audio_frames(&g_sbc_state));
    g_sbc_len = 0;
    g_a2dp_can_send = 0;
}

static void a2dp_timer_cb(btstack_timer_source_t *ts) {
    if (!g_a2dp_streaming) return;
    btstack_run_loop_set_timer(ts, AUDIO_TICK_MS);
    btstack_run_loop_add_timer(ts);
    if (!g_sbc_enc || g_pcm_fd < 0) return;
    unsigned int spf = g_sbc_enc->num_audio_frames(&g_sbc_state);
    int flen = g_sbc_enc->sbc_buffer_length(&g_sbc_state);
    if (spf == 0 || flen <= 0) return;
    int16_t pcm[256 * 2];
    int need_bytes = (int)(spf * 4);
    while ((g_sbc_max_payload - g_sbc_len) >= flen) {
        ssize_t r = read(g_pcm_fd, pcm, (size_t)need_bytes);
        if (r <= 0) break;
        if (r < need_bytes) memset((uint8_t *)pcm + r, 0, (size_t)(need_bytes - r));
        g_sbc_enc->encode_signed_16(&g_sbc_state, pcm, &g_sbc_buf[1 + g_sbc_len]);
        g_sbc_len += flen;
    }
    if (g_sbc_len > 0) {
        if (g_a2dp_can_send) a2dp_send_media();
        else a2dp_source_stream_endpoint_request_can_send_now(g_a2dp_cid, g_local_seid);
    }
}

static void start_a2dp_audio(void) {
    unlink("/tmp/rp2_bt_audio");
    mkfifo("/tmp/rp2_bt_audio", 0666);
    g_pcm_fd = open("/tmp/rp2_bt_audio", O_RDONLY | O_NONBLOCK);
    g_a2dp_streaming = 1;
    g_sbc_len = 0;
    btstack_run_loop_set_timer_handler(&g_aud_timer, a2dp_timer_cb);
    btstack_run_loop_set_timer(&g_aud_timer, AUDIO_TICK_MS);
    btstack_run_loop_add_timer(&g_aud_timer);
}

static void update_connected_summary(void) {
    char msg[64];
    if (g_a2dp_cid && g_hid_cid) {
        snprintf(msg, sizeof(msg), "Audio + Gamepad connected");
        write_state("CONNECTED", msg);
    } else if (g_a2dp_cid) {
        snprintf(msg, sizeof(msg), "%s (Audio)", g_a2dp_name[0] ? g_a2dp_name : "BT Audio");
        write_state("CONNECTED", msg);
    } else if (g_hid_cid) {
        snprintf(msg, sizeof(msg), "%s (Gamepad)", g_hid_name[0] ? g_hid_name : "BT Gamepad");
        write_state("CONNECTED", msg);
    } else {
        write_state(g_scanning ? "SCANNING" : "READY", g_scanning ? "Searching nearby devices..." : "Ready to pair");
    }
}

static void resolve_next_name(void) {
    for (int i = 0; i < g_dev_cnt; i++) {
        if (!g_devs[i].named) {
            g_devs[i].named = 1;
            gap_remote_name_request(g_devs[i].addr, 0, 0);
            return;
        }
    }
    g_scanning = 0;
    write_scan_list();
    update_connected_summary();
}

static void a2dp_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    (void)channel; (void)size;
    if (packet_type != HCI_EVENT_PACKET || hci_event_packet_get_type(packet) != HCI_EVENT_A2DP_META) return;
    uint8_t sub = hci_event_a2dp_meta_get_subevent_code(packet);
    if (sub == A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_SBC_CONFIGURATION) {
        g_sample_rate = a2dp_subevent_signaling_media_codec_sbc_configuration_get_sampling_frequency(packet);
        uint8_t ch = a2dp_subevent_signaling_media_codec_sbc_configuration_get_channel_mode(packet);
        btstack_sbc_channel_mode_t cm = SBC_CHANNEL_MODE_JOINT_STEREO;
        if (ch == AVDTP_CHANNEL_MODE_STEREO) cm = SBC_CHANNEL_MODE_STEREO;
        else if (ch == AVDTP_CHANNEL_MODE_DUAL_CHANNEL) cm = SBC_CHANNEL_MODE_DUAL_CHANNEL;
        else if (ch == AVDTP_CHANNEL_MODE_MONO) cm = SBC_CHANNEL_MODE_MONO;
        uint8_t bl = a2dp_subevent_signaling_media_codec_sbc_configuration_get_block_length(packet);
        uint8_t sb = a2dp_subevent_signaling_media_codec_sbc_configuration_get_subbands(packet);
        uint8_t al = a2dp_subevent_signaling_media_codec_sbc_configuration_get_allocation_method(packet);
        uint8_t bp = a2dp_subevent_signaling_media_codec_sbc_configuration_get_max_bitpool_value(packet);
        g_sbc_enc = btstack_sbc_encoder_bluedroid_init_instance(&g_sbc_state);
        g_sbc_enc->configure(&g_sbc_state, SBC_MODE_STANDARD, bl, sb, al, g_sample_rate, bp, cm);
    } else if (sub == A2DP_SUBEVENT_STREAM_ESTABLISHED) {
        if (a2dp_subevent_stream_established_get_status(packet) == ERROR_CODE_SUCCESS) {
            g_a2dp_cid = a2dp_subevent_stream_established_get_a2dp_cid(packet);
            g_local_seid = a2dp_subevent_stream_established_get_local_seid(packet);
            a2dp_source_start_stream(g_a2dp_cid, g_local_seid);
            update_connected_summary();
        } else {
            g_a2dp_cid = 0;
            update_connected_summary();
        }
    } else if (sub == A2DP_SUBEVENT_STREAM_STARTED) {
        g_sbc_max_payload = a2dp_max_media_payload_size(g_a2dp_cid, g_local_seid);
        if (g_sbc_max_payload > 900) g_sbc_max_payload = 900;
        start_a2dp_audio();
        update_connected_summary();
    } else if (sub == A2DP_SUBEVENT_STREAMING_CAN_SEND_MEDIA_PACKET_NOW) {
        g_a2dp_can_send = 1;
        if (g_sbc_len > 0) a2dp_send_media();
    } else if (sub == A2DP_SUBEVENT_STREAM_RELEASED || sub == A2DP_SUBEVENT_SIGNALING_CONNECTION_RELEASED) {
        stop_a2dp_audio();
        g_a2dp_cid = 0;
        g_a2dp_name[0] = '\0';
        update_connected_summary();
    }
}

static void hid_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    (void)channel; (void)size;
    if (packet_type != HCI_EVENT_PACKET || hci_event_packet_get_type(packet) != HCI_EVENT_HID_META) return;
    uint8_t sub = hci_event_hid_meta_get_subevent_code(packet);
    if (sub == HID_SUBEVENT_CONNECTION_OPENED) {
        if (hid_subevent_connection_opened_get_status(packet) == ERROR_CODE_SUCCESS) {
            g_hid_cid = hid_subevent_connection_opened_get_hid_cid(packet);
            update_connected_summary();
        } else {
            g_hid_cid = 0;
            update_connected_summary();
        }
    } else if (sub == HID_SUBEVENT_DESCRIPTOR_AVAILABLE) {
        if (hid_subevent_descriptor_available_get_status(packet) == ERROR_CODE_SUCCESS) {
            uint16_t cid = hid_subevent_descriptor_available_get_hid_cid(packet);
            const uint8_t *desc = hid_descriptor_storage_get_descriptor_data(cid);
            uint16_t dlen = hid_descriptor_storage_get_descriptor_len(cid);
            setup_uhid(g_hid_name, desc, dlen);
        }
    } else if (sub == HID_SUBEVENT_REPORT) {
        const uint8_t *rep = hid_subevent_report_get_report(packet);
        uint16_t rlen = hid_subevent_report_get_report_len(packet);
        send_uhid_report(rep, rlen);
    } else if (sub == HID_SUBEVENT_CONNECTION_CLOSED) {
        close_uhid();
        g_hid_cid = 0;
        g_hid_name[0] = '\0';
        update_connected_summary();
    }
}

static void hci_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    (void)channel; (void)size;
    if (packet_type != HCI_EVENT_PACKET) return;
    uint8_t ev = hci_event_packet_get_type(packet);
    if (ev == BTSTACK_EVENT_STATE) {
        if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING) {
            g_bt_ready = 1;
            gap_set_local_name("PocketOS-RP2");
            gap_discoverable_control(1);
            gap_connectable_control(1);
            gap_ssp_set_io_capability(SSP_IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
            write_state("READY", "Bluetooth radio active");
        }
    } else if (ev == GAP_EVENT_INQUIRY_RESULT) {
        bd_addr_t addr;
        gap_event_inquiry_result_get_bd_addr(packet, addr);
        uint32_t cod = gap_event_inquiry_result_get_class_of_device(packet);
        int found = -1;
        for (int i = 0; i < g_dev_cnt; i++) {
            if (memcmp(g_devs[i].addr, addr, 6) == 0) { found = i; break; }
        }
        if (found < 0 && g_dev_cnt < MAX_SCAN_DEVS) {
            found = g_dev_cnt++;
            memset(&g_devs[found], 0, sizeof(ScanDev));
            memcpy(g_devs[found].addr, addr, 6);
            g_devs[found].cod = cod;
            g_devs[found].type = classify_cod(cod);
        }
        if (found >= 0 && gap_event_inquiry_result_get_name_available(packet)) {
            int nlen = gap_event_inquiry_result_get_name_len(packet);
            if (nlen > 47) nlen = 47;
            memcpy(g_devs[found].name, gap_event_inquiry_result_get_name(packet), (size_t)nlen);
            g_devs[found].name[nlen] = '\0';
            g_devs[found].named = 1;
        }
        write_scan_list();
    } else if (ev == GAP_EVENT_INQUIRY_COMPLETE) {
        resolve_next_name();
    } else if (ev == HCI_EVENT_REMOTE_NAME_REQUEST_COMPLETE) {
        bd_addr_t addr;
        reverse_bd_addr(&packet[3], addr);
        for (int i = 0; i < g_dev_cnt; i++) {
            if (memcmp(g_devs[i].addr, addr, 6) == 0) {
                if (packet[2] == 0) {
                    snprintf(g_devs[i].name, sizeof(g_devs[i].name), "%s", (const char *)&packet[9]);
                }
                g_devs[i].named = 1;
                break;
            }
        }
        write_scan_list();
        resolve_next_name();
    } else if (ev == HCI_EVENT_PIN_CODE_REQUEST) {
        bd_addr_t addr;
        hci_event_pin_code_request_get_bd_addr(packet, addr);
        gap_pin_code_response(addr, "0000");
    } else if (ev == HCI_EVENT_USER_CONFIRMATION_REQUEST) {
        bd_addr_t addr;
        hci_event_user_confirmation_request_get_bd_addr(packet, addr);
        gap_ssp_confirmation_response(addr);
    }
}

static void handle_cmd_line(char *line) {
    char *nl = strpbrk(line, "\r\n");
    if (nl) *nl = '\0';
    if (!g_bt_ready) return;
    if (strcmp(line, "scan") == 0) {
        g_dev_cnt = 0;
        g_scanning = 1;
        write_scan_list();
        write_state("SCANNING", "Searching nearby devices...");
        gap_inquiry_start(6);
    } else if (strncmp(line, "connect ", 8) == 0) {
        char addr_str[32] = "", type_str[16] = "", name_str[48] = "";
        sscanf(line + 8, "%31s %15s %47[^\n]", addr_str, type_str, name_str);
        bd_addr_t addr;
        if (!sscanf_bd_addr(addr_str, addr)) return;
        if (g_scanning) { gap_inquiry_stop(); g_scanning = 0; }
        write_state("CONNECTING", name_str[0] ? name_str : addr_str);
        if (strcmp(type_str, "AUDIO") == 0) {
            snprintf(g_a2dp_name, sizeof(g_a2dp_name), "%s", name_str[0] ? name_str : addr_str);
            a2dp_source_establish_stream(addr, &g_a2dp_cid);
        } else {
            snprintf(g_hid_name, sizeof(g_hid_name), "%s", name_str[0] ? name_str : addr_str);
            hid_host_connect(addr, HID_PROTOCOL_MODE_REPORT, &g_hid_cid);
        }
    } else if (strcmp(line, "disconnect") == 0) {
        if (g_a2dp_cid) { a2dp_source_disconnect(g_a2dp_cid); stop_a2dp_audio(); g_a2dp_cid = 0; }
        if (g_hid_cid) { hid_host_disconnect(g_hid_cid); close_uhid(); g_hid_cid = 0; }
        update_connected_summary();
    } else if (strncmp(line, "forget ", 7) == 0) {
        bd_addr_t addr;
        if (sscanf_bd_addr(line + 7, addr)) gap_drop_link_key_for_bd_addr(addr);
    }
}

static void cmd_process(btstack_data_source_t *ds, btstack_data_source_callback_type_t cb_type) {
    (void)ds;
    if (cb_type != DATA_SOURCE_CALLBACK_READ || g_cmd_fd < 0) return;
    char buf[256];
    ssize_t r = read(g_cmd_fd, buf, sizeof(buf) - 1);
    if (r <= 0) return;
    buf[r] = '\0';
    char *save = NULL;
    char *tok = strtok_r(buf, "\n", &save);
    while (tok) {
        handle_cmd_line(tok);
        tok = strtok_r(NULL, "\n", &save);
    }
}

int main(void) {
    signal(SIGPIPE, SIG_IGN);
    mkdir("/mnt/internal/bt_keys", 0755);
    write_state("STARTING", "Opening MT6625L Bluetooth");

    btstack_memory_init();
    btstack_run_loop_init(btstack_run_loop_posix_get_instance());

    hci_init(&STPBT_TRANSPORT, NULL);
    hci_set_link_key_db(btstack_link_key_db_fs_instance());

    l2cap_init();
    sdp_init();

    hid_host_init(g_hid_desc_storage, sizeof(g_hid_desc_storage));
    hid_host_register_packet_handler(hid_handler);

    a2dp_source_init();
    a2dp_source_register_packet_handler(a2dp_handler);
    avdtp_stream_endpoint_t *sep = a2dp_source_create_stream_endpoint(
        AVDTP_AUDIO, AVDTP_CODEC_SBC, g_sbc_cap, sizeof(g_sbc_cap), g_sbc_cfg, sizeof(g_sbc_cfg));
    if (sep) g_local_seid = avdtp_local_seid(sep);
    memset(g_a2dp_sdp, 0, sizeof(g_a2dp_sdp));
    a2dp_source_create_sdp_record(g_a2dp_sdp, 0x10001, 0x0001, "PocketOS Audio", "PocketOS");
    sdp_register_service(g_a2dp_sdp);

    gap_set_default_link_policy_settings(LM_LINK_POLICY_ENABLE_SNIFF_MODE | LM_LINK_POLICY_ENABLE_ROLE_SWITCH);
    hci_set_master_slave_policy(HCI_ROLE_MASTER);
    g_hci_cb.callback = &hci_handler;
    hci_add_event_handler(&g_hci_cb);

    unlink("/tmp/rp2_bt_cmd");
    mkfifo("/tmp/rp2_bt_cmd", 0666);
    g_cmd_fd = open("/tmp/rp2_bt_cmd", O_RDWR | O_NONBLOCK);
    if (g_cmd_fd >= 0) {
        btstack_run_loop_set_data_source_fd(&g_cmd_ds, g_cmd_fd);
        btstack_run_loop_set_data_source_handler(&g_cmd_ds, cmd_process);
        btstack_run_loop_enable_data_source_callbacks(&g_cmd_ds, DATA_SOURCE_CALLBACK_READ);
        btstack_run_loop_add_data_source(&g_cmd_ds);
    }

    hci_power_control(HCI_POWER_ON);
    btstack_run_loop_execute();
    return 0;
}
