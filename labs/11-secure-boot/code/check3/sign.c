#include "lab.h"
#include "sha1.h"

/*
 * CHECKPOINT 3: compute the three boot tags.
 *
 * The tags (message authentication codes if we want to be specific) will just be computed using HMAC-SHA1. For each tag, call
 * hmac_sha1_update() on the complete file contents in the order shown:
 *
 *   bootsig.bin = HMAC-SHA1(ROM key, bootcode.bin)
 *
 *   2ndsig.bin  = HMAC-SHA1(firmware key, config.txt || start_cd.elf || fixup_cd.dat)
 *
 *   3rdsig.bin  = HMAC-SHA1(firmware key, config.txt || config.txt || kernel.img)
 *
 * Pass the key to hmac_sha1_init(), not hmac_sha1_update(). Include the
 * 512-byte prefix of bootcode.bin and do not add terminating NUL bytes.
 */
int make_boot_tags(const uint8_t rom_key[KEY_BYTES],
                   const uint8_t firmware_key[KEY_BYTES],
                   const struct file_bytes files[BOOT_FILE_COUNT],
                   uint8_t tags[BOOT_TAG_COUNT][HMAC_SHA1_BYTES]) {
    /* TODO: use a separate HMAC context for each formula above.
     * The wrapper writes the .bin files; this function only fills tags.
     * Return 1 after filling all three rows of tags.
     */

    hmac_sha1_ctx bootsig, secondsig, thirdsig;

    hmac_sha1_init(&bootsig, rom_key, KEY_BYTES);
    hmac_sha1_update(&bootsig, files[BOOTCODE_FILE].data, files[BOOTCODE_FILE].size);
    hmac_sha1_final(&bootsig, tags[0]);

    hmac_sha1_init(&secondsig, firmware_key, KEY_BYTES);
    hmac_sha1_update(&secondsig, files[CONFIG_FILE].data, files[CONFIG_FILE].size);
    hmac_sha1_update(&secondsig, files[START_FILE].data, files[START_FILE].size);
    hmac_sha1_update(&secondsig, files[FIXUP_FILE].data, files[FIXUP_FILE].size);
    hmac_sha1_final(&secondsig, tags[1]);

    hmac_sha1_init(&thirdsig, firmware_key, KEY_BYTES);
    hmac_sha1_update(&thirdsig, files[CONFIG_FILE].data, files[CONFIG_FILE].size);
    hmac_sha1_update(&thirdsig, files[CONFIG_FILE].data, files[CONFIG_FILE].size);
    hmac_sha1_update(&thirdsig, files[KERNEL_FILE].data, files[KERNEL_FILE].size);
    hmac_sha1_final(&thirdsig, tags[2]);

    return 1;
}
