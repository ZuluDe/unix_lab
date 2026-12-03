#include <linux/delay.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/proc_fs.h>
#include <linux/random.h>
#include <linux/slab.h>
#include <linux/version.h>
#include <linux/workqueue.h>

struct lab_work {
	struct work_struct work;
	unsigned int id;
	unsigned int stages;
	unsigned int completed;
};

static struct workqueue_struct *wq;
static struct proc_dir_entry *proc_entry;
static struct lab_work *tasks[4];
static DEFINE_MUTEX(lock);

static void lab_work_handler(struct work_struct *work)
{
	struct lab_work *item;
	unsigned int stage;

	item = container_of(work, struct lab_work, work);
	pr_info("(tsulab) work %u start\n", item->id);

	for (stage = 0; stage < item->stages; ++stage) {
		pr_info("(tsulab) work %u: stage %u/%u\n",
			item->id, stage + 1, item->stages);
		msleep(1000);

		mutex_lock(&lock);
		item->completed = stage + 1;
		mutex_unlock(&lock);
	}

	pr_info("(tsulab) work %u finish\n", item->id);
}

static ssize_t tsulab_read(struct file *file, char __user *buf, size_t len, loff_t *off)
{
	char out[256];
	int pos = 0;
	int i;

	mutex_lock(&lock);
	for (i = 0; i < 4; i++) {
		const char *status;

		if (tasks[i]->completed == 0)
			status = "queued";
		else if (tasks[i]->completed < tasks[i]->stages)
			status = "running";
		else
			status = "done";

		pos += scnprintf(out + pos, sizeof(out) - pos,
				 "work %u: %s (%u/%u)\n",
				 tasks[i]->id, status,
				 tasks[i]->completed, tasks[i]->stages);
	}
	mutex_unlock(&lock);

	return simple_read_from_buffer(buf, len, off, out, pos);
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
static const struct proc_ops fops = {
	.proc_read = tsulab_read,
};
#else
static const struct file_operations fops = {
	.read = tsulab_read,
};
#endif

static int __init tsulab_init(void)
{
	int i;
	unsigned int r;

	wq = alloc_workqueue("tsulab_queue", WQ_UNBOUND, 2);
	if (!wq)
		return -ENOMEM;

	for (i = 0; i < 4; i++) {
		tasks[i] = kmalloc(sizeof(*tasks[i]), GFP_KERNEL);
		if (!tasks[i]) {
			flush_workqueue(wq);
			destroy_workqueue(wq);
			while (--i >= 0)
				kfree(tasks[i]);
			return -ENOMEM;
		}

		get_random_bytes(&r, sizeof(r));
		tasks[i]->id = i + 1;
		tasks[i]->stages = 2 + (r % 4);
		tasks[i]->completed = 0;

		INIT_WORK(&tasks[i]->work, lab_work_handler);
		queue_work(wq, &tasks[i]->work);
	}

	proc_entry = proc_create("tsulab", 0444, NULL, &fops);
	if (!proc_entry) {
		flush_workqueue(wq);
		destroy_workqueue(wq);
		for (i = 0; i < 4; i++)
			kfree(tasks[i]);
		return -ENOMEM;
	}

	pr_info("(tsulab) load 4 works queued\n");
	return 0;
}

static void __exit tsulab_exit(void)
{
	int i;

	proc_remove(proc_entry);

	flush_workqueue(wq);
	destroy_workqueue(wq);

	for (i = 0; i < 4; i++) {
		pr_info("(tsulab) work %u: complet %u/%u\n",
			tasks[i]->id, tasks[i]->completed, tasks[i]->stages);
		kfree(tasks[i]);
	}

	pr_info("(tsulab) finish\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);

MODULE_LICENSE("GPL");
