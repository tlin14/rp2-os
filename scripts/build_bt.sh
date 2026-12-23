#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
if [ ! -d "$ROOT_DIR/build/btstack/.git" ]; then
    git clone --depth 1 https://github.com/bluekitchen/btstack.git "$ROOT_DIR/build/btstack"
fi

docker run --rm --platform linux/arm/v7 -v "$ROOT_DIR:/work" rp2os-builder sh -euc '
BT=/work/build/btstack
OUT=/work/build/bt_obj
mkdir -p "$OUT"

INCS="-I/work/os/src/rp2_bt -I$BT/src -I$BT/src/classic -I$BT/platform/posix -I$BT/3rd-party/bluedroid/encoder/include -I$BT/3rd-party/bluedroid/decoder/include -I$BT/3rd-party/rijndael -I$BT/3rd-party/yxml -I$BT/3rd-party/md5 -I$BT/3rd-party/tinydir"
CFLAGS="-O2 -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard $INCS"

SRCS="
/work/os/src/rp2_bt/rp2_bt.c
$BT/platform/posix/btstack_run_loop_posix.c
$BT/platform/posix/btstack_link_key_db_fs.c
$BT/src/btstack_linked_list.c
$BT/src/btstack_memory.c
$BT/src/btstack_memory_pool.c
$BT/src/btstack_run_loop.c
$BT/src/btstack_util.c
$BT/src/btstack_hid_parser.c
$BT/src/btstack_ring_buffer.c
$BT/src/btstack_tlv.c
$BT/src/hci.c
$BT/src/hci_cmd.c
$BT/src/hci_dump.c
$BT/src/l2cap.c
$BT/src/l2cap_signaling.c
$BT/src/ad_parser.c
$BT/src/classic/sdp_util.c
$BT/src/classic/sdp_server.c
$BT/src/classic/sdp_client.c
$BT/src/classic/sdp_client_rfcomm.c
$BT/src/classic/hid_host.c
$BT/src/classic/avdtp.c
$BT/src/classic/avdtp_initiator.c
$BT/src/classic/avdtp_acceptor.c
$BT/src/classic/avdtp_source.c
$BT/src/classic/avdtp_util.c
$BT/src/classic/a2dp.c
$BT/src/classic/a2dp_source.c
$BT/src/classic/btstack_sbc_bluedroid.c
$BT/src/classic/btstack_sbc_encoder_bluedroid.c
$BT/src/classic/btstack_sbc_plc.c
$BT/3rd-party/bluedroid/decoder/srce/alloc.c
$BT/3rd-party/bluedroid/decoder/srce/bitalloc.c
$BT/3rd-party/bluedroid/decoder/srce/bitalloc-sbc.c
$BT/3rd-party/bluedroid/decoder/srce/bitstream-decode.c
$BT/3rd-party/bluedroid/decoder/srce/decoder-oina.c
$BT/3rd-party/bluedroid/decoder/srce/decoder-private.c
$BT/3rd-party/bluedroid/decoder/srce/decoder-sbc.c
$BT/3rd-party/bluedroid/decoder/srce/dequant.c
$BT/3rd-party/bluedroid/decoder/srce/framing.c
$BT/3rd-party/bluedroid/decoder/srce/framing-sbc.c
$BT/3rd-party/bluedroid/decoder/srce/oi_codec_version.c
$BT/3rd-party/bluedroid/decoder/srce/synthesis-sbc.c
$BT/3rd-party/bluedroid/decoder/srce/synthesis-dct8.c
$BT/3rd-party/bluedroid/decoder/srce/synthesis-8-generated.c
$BT/3rd-party/bluedroid/encoder/srce/sbc_analysis.c
$BT/3rd-party/bluedroid/encoder/srce/sbc_dct.c
$BT/3rd-party/bluedroid/encoder/srce/sbc_dct_coeffs.c
$BT/3rd-party/bluedroid/encoder/srce/sbc_enc_bit_alloc_mono.c
$BT/3rd-party/bluedroid/encoder/srce/sbc_enc_bit_alloc_ste.c
$BT/3rd-party/bluedroid/encoder/srce/sbc_enc_coeffs.c
$BT/3rd-party/bluedroid/encoder/srce/sbc_encoder.c
$BT/3rd-party/bluedroid/encoder/srce/sbc_packing.c
"

OBJS=""
for s in $SRCS; do
    o="$OUT/$(basename "$s" .c).o"
    if [ ! -f "$o" ] || [ "$s" -nt "$o" ]; then
        gcc $CFLAGS -c "$s" -o "$o"
    fi
    OBJS="$OBJS $o"
done

gcc -static -O2 -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard $OBJS -lm -o /work/build/rp2-bt
strip /work/build/rp2-bt
ls -lh /work/build/rp2-bt
'
