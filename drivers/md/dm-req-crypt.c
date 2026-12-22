// SPDX-License-Identifier: GPL-2.0-only
/*
 * req-crypt: full disk encryption by the inline crypto engine of the host
 *
 * Takes the table of the request based target of the 3.18 msm kernel, whose
 * on-disk format it keeps: AES-128-XTS with 512 byte data units, the IV being
 * the sector number on the whole disk, not on the partition. The key was put
 * in a slot of the engine by TrustZone, the table only has the slot number.
 */

#include <linux/bio.h>
#include <linux/blkdev.h>
#include <linux/device-mapper.h>
#include <linux/module.h>
#include <crypto/ice.h>

#define DM_MSG_PREFIX "req-crypt"

struct req_crypt {
	struct dm_dev *dev;
	sector_t start;
};

/*
 * <cipher> <key slot> <iv_offset> <dev_path> <start> fde_enabled ice [...]
 *
 * vold adds one more argument, ignored by the 3.18 target as well.
 */
static int req_crypt_ctr(struct dm_target *ti, unsigned int argc, char **argv)
{
	struct req_crypt *rc;
	unsigned long long start;
	char dummy;
	u16 slot;
	int err;

	if (argc < 7) {
		ti->error = "Not enough arguments";
		return -EINVAL;
	}
	if (strcmp(argv[0], "aes-xts")) {
		ti->error = "Unsupported cipher";
		return -EINVAL;
	}
	if (kstrtou16(argv[1], 0, &slot) || slot != ICE_FDE_KEY_INDEX) {
		ti->error = "Unsupported key slot";
		return -EINVAL;
	}
	if (strcmp(argv[2], "0")) {
		ti->error = "Unsupported IV offset";
		return -EINVAL;
	}
	if (sscanf(argv[4], "%llu%c", &start, &dummy) != 1 ||
	    start != (sector_t)start) {
		ti->error = "Invalid device sector";
		return -EINVAL;
	}
	if (strcmp(argv[5], "fde_enabled") || strcmp(argv[6], "ice")) {
		ti->error = "Only the fde_enabled ice mode is supported";
		return -EINVAL;
	}

	rc = kzalloc(sizeof(*rc), GFP_KERNEL);
	if (!rc) {
		ti->error = "Cannot allocate context";
		return -ENOMEM;
	}
	rc->start = start;

	err = dm_get_device(ti, argv[3], dm_table_get_mode(ti->table),
			    &rc->dev);
	if (err) {
		ti->error = "Device lookup failed";
		goto free_rc;
	}
	if (!blk_queue_ice_fde(bdev_get_queue(rc->dev->bdev))) {
		ti->error = "Device without inline full disk encryption";
		err = -EOPNOTSUPP;
		goto put_device;
	}

	/* No discard, as in 3.18 */
	ti->num_flush_bios = 1;
	ti->private = rc;
	DMINFO("mapping %s with key slot %u", argv[3], slot);
	return 0;

put_device:
	dm_put_device(ti, rc->dev);
free_rc:
	kfree(rc);
	return err;
}

static void req_crypt_dtr(struct dm_target *ti)
{
	struct req_crypt *rc = ti->private;

	dm_put_device(ti, rc->dev);
	kfree(rc);
}

static int req_crypt_map(struct dm_target *ti, struct bio *bio)
{
	struct req_crypt *rc = ti->private;

	bio_set_dev(bio, rc->dev->bdev);

	/* An empty flush has no data to encrypt */
	if (!bio_sectors(bio))
		return DM_MAPIO_REMAPPED;

	if (WARN_ON_ONCE(bio_op(bio) != REQ_OP_READ &&
			 bio_op(bio) != REQ_OP_WRITE) ||
	    WARN_ON_ONCE(bio_has_crypt_ctx(bio)))
		return DM_MAPIO_KILL;

	bio->bi_iter.bi_sector = rc->start +
				 dm_target_offset(ti, bio->bi_iter.bi_sector);
	/* The host uses the sector of the request on the disk as the IV */
	bio->bi_opf |= REQ_ICE_FDE;
	return DM_MAPIO_REMAPPED;
}

static int req_crypt_iterate_devices(struct dm_target *ti,
				     iterate_devices_callout_fn fn, void *data)
{
	struct req_crypt *rc = ti->private;

	return fn(ti, rc->dev, rc->start, ti->len, data);
}

static struct target_type req_crypt_target = {
	.name = "req-crypt",
	.version = {2, 0, 0},
	.module = THIS_MODULE,
	.ctr = req_crypt_ctr,
	.dtr = req_crypt_dtr,
	.map = req_crypt_map,
	.iterate_devices = req_crypt_iterate_devices,
};

static int __init req_crypt_init(void)
{
	return dm_register_target(&req_crypt_target);
}
module_init(req_crypt_init);

MODULE_DESCRIPTION(DM_NAME " target for inline full disk encryption");
MODULE_LICENSE("GPL v2");
