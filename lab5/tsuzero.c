#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/version.h>
#include <linux/blkdev.h>
#include <linux/blk-mq.h>

#define DEV_NAME "tsuzero"
#define SECTOR_BYTES 512
#define TOTAL_SECTORS 2048

static int major = 0;
static struct gendisk* disk = NULL;
static struct blk_mq_tag_set tag_set;

static blk_status_t tsuzero_queue_rq(struct blk_mq_hw_ctx* hctx,
    const struct blk_mq_queue_data* bd)
{
    struct request* rq = bd->rq;
    struct bio_vec bvec;
    struct req_iterator iter;

    blk_mq_start_request(rq);

    if (rq_data_dir(rq) != READ) {
        blk_mq_end_request(rq, BLK_STS_NOTSUPP);
        return BLK_STS_NOTSUPP;
    }

    rq_for_each_segment(bvec, rq, iter) {
        void* buf = page_address(bvec.bv_page) + bvec.bv_offset;
        memset(buf, 0, bvec.bv_len);
    }

    blk_mq_end_request(rq, BLK_STS_OK);
    return BLK_STS_OK;
}

static const struct blk_mq_ops mq_ops = {
    .queue_rq = tsuzero_queue_rq,
};

static const struct block_device_operations fops = {
    .owner = THIS_MODULE,
};

static int __init tsuzero_init(void)
{
    int err;

    major = register_blkdev(0, DEV_NAME);
    if (major < 0)
        return major;

    memset(&tag_set, 0, sizeof(tag_set));
    tag_set.ops = &mq_ops;
    tag_set.nr_hw_queues = 1;
    tag_set.queue_depth = 64;
    tag_set.numa_node = NUMA_NO_NODE;

    err = blk_mq_alloc_tag_set(&tag_set);
    if (err) {
        unregister_blkdev(major, DEV_NAME);
        return err;
    }

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 9, 0)
    disk = blk_mq_alloc_disk(&tag_set, NULL, NULL);
#else
    disk = blk_mq_alloc_disk(&tag_set, NULL);
#endif
    if (IS_ERR(disk)) {
        err = PTR_ERR(disk);
        blk_mq_free_tag_set(&tag_set);
        unregister_blkdev(major, DEV_NAME);
        return err;
    }

    disk->major = major;
    disk->first_minor = 0;
    disk->minors = 1;
    disk->fops = &fops;
    snprintf(disk->disk_name, DISK_NAME_LEN, DEV_NAME);
    set_capacity(disk, TOTAL_SECTORS);

    err = add_disk(disk);
    if (err) {
        put_disk(disk);
        blk_mq_free_tag_set(&tag_set);
        unregister_blkdev(major, DEV_NAME);
        return err;
    }

    pr_info("tsuzero: loaded (/dev/%s, major=%d)\n", DEV_NAME, major);
    return 0;
}

static void __exit tsuzero_exit(void)
{
    if (disk) {
        del_gendisk(disk);
        put_disk(disk);
    }
    blk_mq_free_tag_set(&tag_set);
    unregister_blkdev(major, DEV_NAME);
    pr_info("tsuzero: unloaded\n");
}

module_init(tsuzero_init);
module_exit(tsuzero_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Student");
MODULE_DESCRIPTION("Block device /dev/zero emulator");
