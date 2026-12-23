#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#define WMT_DETECT_IOC_MAGIC 'w'
#define COMBO_IOCTL_SET_CHIP_ID    _IOW(WMT_DETECT_IOC_MAGIC, 1, int)
#define COMBO_IOCTL_GET_SOC_CHIPID _IOR(WMT_DETECT_IOC_MAGIC, 3, int)
#define COMBO_IOCTL_DO_MODULE_INIT _IOR(WMT_DETECT_IOC_MAGIC, 4, int)

#define WMT_IOC_MAGIC 0xa0
#define WMT_IOCTL_SET_PATCH_NAME _IOW(WMT_IOC_MAGIC, 4, char *)
#define WMT_IOCTL_SET_STP_MODE   _IOW(WMT_IOC_MAGIC, 5, int)
#define WMT_IOCTL_SET_PATCH_NUM  _IOW(WMT_IOC_MAGIC, 14, int)
#define WMT_IOCTL_SET_PATCH_INFO _IOW(WMT_IOC_MAGIC, 15, char *)

typedef struct {
    uint32_t dowloadSeq;
    uint8_t addRess[4];
    char patchName[256];
} WmtPatchInfo;

static void send_patch_table(int sfd) {
    static const char *FILES[2] = {
        "ROMv2_lm_patch_1_1_hdr.bin",
        "ROMv2_lm_patch_1_0_hdr.bin"
    };
    WmtPatchInfo infos[2];
    int count = 0;
    for (int i = 0; i < 2; i++) {
        char path[256];
        snprintf(path, sizeof(path), "/etc/firmware/%s", FILES[i]);
        int pfd = open(path, O_RDONLY);
        if (pfd < 0) continue;
        uint8_t hdr[32];
        ssize_t n = read(pfd, hdr, sizeof(hdr));
        close(pfd);
        if (n < 28) continue;
        memset(&infos[count], 0, sizeof(infos[count]));
        infos[count].dowloadSeq = (uint32_t)(hdr[24] & 0x0f);
        if (infos[count].dowloadSeq == 0) infos[count].dowloadSeq = (uint32_t)(count + 1);
        memcpy(infos[count].addRess, hdr + 24, 4);
        infos[count].addRess[0] = 0;
        snprintf(infos[count].patchName, sizeof(infos[count].patchName), "/etc/firmware/%s", FILES[i]);
        count++;
    }
    if (count > 0) {
        ioctl(sfd, WMT_IOCTL_SET_PATCH_NUM, count);
        for (int i = 0; i < count; i++) {
            ioctl(sfd, WMT_IOCTL_SET_PATCH_INFO, &infos[i]);
        }
    }
}

int main(void) {
    int chip = 0x6580;
    int fd = open("/dev/wmtdetect", O_RDWR);
    if (fd >= 0) {
        int c = ioctl(fd, COMBO_IOCTL_GET_SOC_CHIPID, 0);
        if (c > 0) chip = c;
        ioctl(fd, COMBO_IOCTL_SET_CHIP_ID, chip);
        ioctl(fd, COMBO_IOCTL_DO_MODULE_INIT, chip);
        close(fd);
    }

    usleep(300000);
    mknod("/dev/stpwmt", S_IFCHR | 0660, makedev(190, 0));
    mknod("/dev/wmtWifi", S_IFCHR | 0660, makedev(153, 0));

    int sfd = open("/dev/stpwmt", O_RDWR);
    if (sfd >= 0) {
        char patch[256] = "/etc/firmware/ROMv2_lm_patch_1_1_hdr.bin";
        ioctl(sfd, WMT_IOCTL_SET_PATCH_NAME, patch);
        ioctl(sfd, WMT_IOCTL_SET_STP_MODE, (2 << 4) | 3);
        send_patch_table(sfd);

        pid_t pid = fork();
        if (pid == 0) {
            setsid();
            char buf[256];
            while (1) {
                ssize_t n = read(sfd, buf, sizeof(buf) - 1);
                if (n > 0) {
                    buf[n] = '\0';
                    if (strstr(buf, "srh_patch") != NULL) {
                        send_patch_table(sfd);
                    }
                    ssize_t w = write(sfd, "ok", 2);
                    (void)w;
                } else {
                    usleep(50000);
                }
            }
        }
        close(sfd);
    }

    usleep(300000);
    int wfd = open("/dev/wmtWifi", O_WRONLY);
    if (wfd >= 0) {
        ssize_t wr = write(wfd, "1", 1);
        (void)wr;
        close(wfd);
    }
    return 0;
}
