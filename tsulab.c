#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/jiffies.h>
#include <linux/workqueue.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/random.h>

#define PROCFS_NAME "tsulab"

static struct proc_dir_entry* proc_file;
static struct workqueue_struct* queue;

struct lab_work {
    struct work_struct work;
    unsigned int id;
    unsigned int stages;
    unsigned int completed;
};

static void lab_work_handler(struct work_struct* work)
{
    struct lab_work* item;
    unsigned int stage;

    item = container_of(work, struct lab_work, work);

    pr_info("tsulab: work %u started. Total stages: %u\n", item->id, item->stages);

    for (stage = 0; stage < item->stages; ++stage) {
        pr_info("tsulab: work %u: stage %u/%u\n", item->id, stage + 1, item->stages);

        msleep(1000);
        item->completed = stage + 1;
    }

    pr_info("tsulab: work %u finished\n", item->id);

    kfree(item);
}

static ssize_t procfile_read(struct file* file, char __user* buffer, size_t buffer_length, loff_t* offset)
{
    char message[128];
    int len;
    unsigned long uptime_sec;

    if (*offset != 0)
        return 0;

    uptime_sec = jiffies_to_msecs(get_jiffies_64()) / 1000;
    len = snprintf(message, sizeof(message), "OperSys work: %lu second\n", uptime_sec);

    if (len > buffer_length)
        len = buffer_length;

    if (copy_to_user(buffer, message, len))
        return -EFAULT;

    *offset += len;
    return len;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
static const struct proc_ops proc_file_ops = {
    .proc_read = procfile_read,
};
#else
static const struct file_operations proc_file_ops = {
    .read = procfile_read,
};
#endif


static int __init tsulab_init(void)
{
    int i;
    const int num_works = 5;

    proc_file = proc_create(PROCFS_NAME, 0644, NULL, &proc_file_ops);
    if (!proc_file) {
        pr_err("Failed to create /proc/%s\n", PROCFS_NAME);
        return -ENOMEM;
    }

    queue = alloc_workqueue("tsulab_queue", WQ_UNBOUND, 2);
    if (!queue) {
        pr_err("Failed to create workqueue\n");
        proc_remove(proc_file);
        return -ENOMEM;
    }

    for (i = 0; i < num_works; i++) {
        struct lab_work* item;

        item = kmalloc(sizeof(*item), GFP_KERNEL);
        if (!item) {
            pr_err("Failed to allocate memory for work %d\n", i);
            break;
        }

        item->id = i + 1;
        item->completed = 0;
        item->stages = (get_random_u32() % 4) + 2;

        INIT_WORK(&item->work, lab_work_handler);
        queue_work(queue, &item->work);
    }

    pr_info("Welcome to the Tomsk State University\n");
    return 0;
}

static void __exit tsulab_exit(void)
{
    if (queue) {
        flush_workqueue(queue);
        destroy_workqueue(queue);
        pr_info("tsulab: all works finished, queue destroyed\n");
    }

    proc_remove(proc_file);
    pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);

MODULE_LICENSE("GPL");