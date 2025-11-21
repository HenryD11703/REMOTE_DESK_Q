#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/mm.h>
#include <linux/uaccess.h>
#include <linux/kernel_stat.h>  // Para kernel_cpustat
#include <linux/sched/stat.h>   // Para get_idle_time() y get_iowait_time()
#include <linux/tick.h>
#include <linux/smp.h>

/*
 * Syscall para obtener el porcentaje de uso de la memoria RAM.
 * Recibe un puntero a un entero en el espacio de usuario.
*/
SYSCALL_DEFINE1(usac_get_ram_usage, int __user *, ram_percentage)
{
    struct sysinfo si;
    unsigned long total_ram;
    unsigned long free_ram;
    unsigned long used_ram;
    int percentage;

    // si_meminfo() llena la estructura sysinfo con los datos de la memoria.
    si_meminfo(&si);

    total_ram = si.totalram;
    free_ram = si.freeram;
    used_ram = total_ram - free_ram;

    if (total_ram == 0) {
        return -EINVAL; // Evitar división por cero
    }

    // Calculamos el porcentaje
    percentage = (int)(used_ram * 100 / total_ram);

    // put_user() copia de forma segura el valor del kernel al espacio de usuario.
    if (put_user(percentage, ram_percentage)) {
        return -EFAULT; // Error si la dirección de memoria no es válida
    }

    printk(KERN_INFO "USACLinux - Syscall usac_get_ram_usage: %d%%\n", percentage);
    return 0; // Éxito
}

/*
 * Syscall para obtener el porcentaje de uso de la CPU.
 * Calcula el uso promedio de todas las CPUs del sistema.
 * Recibe un puntero a un entero en el espacio de usuario.
*/
SYSCALL_DEFINE1(usac_get_cpu_usage, int __user *, cpu_percentage)
{
    int cpu;
    u64 user_time = 0, nice_time = 0, system_time = 0, idle_time = 0;
    u64 iowait_time = 0, irq_time = 0, softirq_time = 0, steal_time = 0;
    u64 total_time, busy_time;
    int percentage;

    // Iteramos sobre todas las CPUs en línea
    for_each_possible_cpu(cpu) {
        struct kernel_cpustat *kcs = &kcpustat_cpu(cpu);
        
        user_time    += kcs->cpustat[CPUTIME_USER];
        nice_time    += kcs->cpustat[CPUTIME_NICE];
        system_time  += kcs->cpustat[CPUTIME_SYSTEM];
        idle_time    += get_idle_time(kcs, cpu);
        iowait_time  += kcs->cpustat[CPUTIME_IOWAIT];
        irq_time     += kcs->cpustat[CPUTIME_IRQ];
        softirq_time += kcs->cpustat[CPUTIME_SOFTIRQ];
        steal_time   += kcs->cpustat[CPUTIME_STEAL];
    }

    // Tiempo total = tiempo ocupado + tiempo idle
    busy_time = user_time + nice_time + system_time + irq_time + softirq_time + steal_time;
    total_time = busy_time + idle_time + iowait_time;

    // Evitar división por cero
    if (total_time == 0) {
        return -EINVAL;
    }

    // Calcular porcentaje de uso (tiempo ocupado / tiempo total * 100)
    percentage = (int)((busy_time * 100) / total_time);

    // Limitar el porcentaje entre 0 y 100
    if (percentage > 100) {
        percentage = 100;
    } else if (percentage < 0) {
        percentage = 0;
    }

    // Copiar el resultado al espacio de usuario
    if (put_user(percentage, cpu_percentage)) {
        return -EFAULT;
    }

    printk(KERN_INFO "USACLinux - Syscall usac_get_cpu_usage: %d%%\n", percentage);
    return 0; // Éxito
}