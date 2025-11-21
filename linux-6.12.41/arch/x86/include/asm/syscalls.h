/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * syscalls.h - Linux syscall interfaces (arch-specific)
 *
 * Copyright (c) 2008 Jaswinder Singh Rajput
 */

#ifndef _ASM_X86_SYSCALLS_H
#define _ASM_X86_SYSCALLS_H

/* Common in X86_32 and X86_64 */
/* kernel/ioport.c */

long ksys_ioperm(unsigned long from, unsigned long num, int turn_on);
asmlinkage long sys_usac_control(int type, int arg1, int arg2);
asmlinkage long sys_usac_get_ram_usage(int __user *ram_percentage);
asmlinkage long sys_usac_get_cpu_usage(int __user *cpu_percentage);
asmlinkage long sys_usac_user_login(const char __user *username, const char __user *password);
asmlinkage long sys_usac_user_logout(void);
asmlinkage long sys_usac_capture_screen(struct usac_screen_capture_info __user *info);

#endif /* _ASM_X86_SYSCALLS_H */
