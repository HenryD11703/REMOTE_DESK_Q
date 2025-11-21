#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/mutex.h>
#include <linux/uaccess.h>
#include <linux/vmalloc.h>
#include <linux/fb.h>
#include <linux/console.h>

#define MAX_MESSAGE_SIZE 4096

struct screen_capture_info {
	__u32 width;
	__u32 height;
	__u32 bpp;
	__u32 stride;
	__u64 buffer_size;
	void __user *buffer;
};

static DEFINE_MUTEX(capture_mutex);

extern struct fb_info *registered_fb[FB_MAX];
extern int num_registered_fb;

static int capture_screen_fb0(struct screen_capture_info __user *user_info)
{
	struct fb_info *fb_info;
	struct screen_capture_info info;
	void *kernel_buffer = NULL;
	unsigned long fb_size;
	int ret = 0;

	printk(KERN_INFO "sys_capture_screen: Iniciando captura desde fb0\n");

	if (num_registered_fb < 1) {
		printk(KERN_ERR
		       "sys_capture_screen: No hay framebuffers registrados\n");
		return -ENODEV;
	}

	console_lock();
	fb_info = registered_fb[0];
	if (!fb_info) {
		console_unlock();
		printk(KERN_ERR "sys_capture_screen: No se encontró fb0\n");
		return -ENODEV;
	}

	if (copy_from_user(&info, user_info, sizeof(info))) {
		console_unlock();
		return -EFAULT;
	}

	info.width = fb_info->var.xres;
	info.height = fb_info->var.yres;
	info.bpp = fb_info->var.bits_per_pixel;
	info.stride = fb_info->fix.line_length;
	fb_size = info.height * info.stride;
	info.buffer_size = fb_size;

	printk(KERN_INFO
	       "sys_capture_screen: Pantalla %dx%d, %d bpp, stride %d, size %lu\n",
	       info.width, info.height, info.bpp, info.stride, fb_size);

	if (!info.buffer) {
		ret = 0;
		goto copy_info_and_exit;
	}

	if (!fb_info->screen_base) {
		printk(KERN_ERR
		       "sys_capture_screen: Framebuffer sin memoria mapeada\n");
		ret = -ENODEV;
		goto copy_info_and_exit;
	}

	kernel_buffer = vzalloc(fb_size);
	if (!kernel_buffer) {
		printk(KERN_ERR
		       "sys_capture_screen: No se pudo asignar memoria\n");
		ret = -ENOMEM;
		goto copy_info_and_exit;
	}

	memcpy(kernel_buffer, fb_info->screen_base, fb_size);

	if (copy_to_user(info.buffer, kernel_buffer, fb_size)) {
		printk(KERN_ERR
		       "sys_capture_screen: Error copiando a espacio de usuario\n");
		ret = -EFAULT;
		goto cleanup;
	}

	printk(KERN_INFO
	       "sys_capture_screen: Captura completada exitosamente\n");

cleanup:
	if (kernel_buffer)
		vfree(kernel_buffer);

copy_info_and_exit:
	console_unlock();

	if (copy_to_user(user_info, &info, sizeof(info)) && ret == 0)
		ret = -EFAULT;

	return ret;
}

SYSCALL_DEFINE1(usac_capture_screen, struct screen_capture_info __user *, user_info)
{
	int ret;

	if (!user_info)
		return -EINVAL;

	mutex_lock(&capture_mutex);
	ret = capture_screen_fb0(user_info);
	mutex_unlock(&capture_mutex);

	return ret;
}
