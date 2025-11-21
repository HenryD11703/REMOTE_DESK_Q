#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/input.h>
#include <linux/uaccess.h>
#include <linux/list.h>

// Variables externas para acceder a la lista de dispositivos de entrada
extern struct list_head input_dev_list;

// Función auxiliar para encontrar un dispositivo de mouse
static struct input_dev *find_mouse_device(void)
{
    struct input_dev *dev;
    
    list_for_each_entry(dev, &input_dev_list, node) {
        if (test_bit(EV_REL, dev->evbit) &&
            test_bit(REL_X, dev->relbit) &&
            test_bit(REL_Y, dev->relbit)) {
            return dev;
        }
    }
    
    return NULL;
}

// Función auxiliar para encontrar un dispositivo de teclado que soporte un keycode específico
static struct input_dev *find_keyboard_device(int keycode)
{
    struct input_dev *dev;
    
    list_for_each_entry(dev, &input_dev_list, node) {
        if (test_bit(EV_KEY, dev->evbit) && test_bit(keycode, dev->keybit)) {
            return dev;
        }
    }
    
    return NULL;
}

// Función auxiliar para encontrar un dispositivo que soporte botones de mouse
static struct input_dev *find_mouse_button_device(int button)
{
    struct input_dev *dev;
    
    list_for_each_entry(dev, &input_dev_list, node) {
        if (test_bit(EV_KEY, dev->evbit) && test_bit(button, dev->keybit)) {
            return dev;
        }
    }
    
    return NULL;
}

/*
 * Syscall para controlar el mouse y el teclado.
 * type: 0=Mover Mouse, 1=Clic Mouse, 2=Tecla Teclado
 * arg1: Depende del tipo (ej: desplazamiento X, botón, tecla)
 * arg2: Depende del tipo (ej: desplazamiento Y, estado clic/tecla)
 */
SYSCALL_DEFINE3(usac_control, int, type, int, arg1, int, arg2)
{
    struct input_dev *dev = NULL;
    
    printk(KERN_INFO "usac_control: type=%d, arg1=%d, arg2=%d\n", type, arg1, arg2);
    
    switch (type) {
        case 0: // Mover Mouse (movimiento relativo)
            dev = find_mouse_device();
            if (!dev) {
                printk(KERN_ERR "usac_control: No se encontró dispositivo de mouse\n");
                return -ENODEV;
            }
            
            input_report_rel(dev, REL_X, arg1);
            input_report_rel(dev, REL_Y, arg2);
            input_sync(dev);
            
            printk(KERN_INFO "usac_control: Mouse movido (%d, %d) en dispositivo %s\n", 
                   arg1, arg2, dev->name);
            break;
            
        case 1: // Clic del Mouse
            // arg1 = BTN_LEFT o BTN_RIGHT, arg2 = 1 (press) o 0 (release)
            dev = find_mouse_button_device(arg1);
            if (!dev) {
                printk(KERN_ERR "usac_control: No se encontró dispositivo que soporte el botón %d\n", arg1);
                return -ENODEV;
            }
            
            input_report_key(dev, arg1, arg2);
            input_sync(dev);
            
            printk(KERN_INFO "usac_control: Botón %d %s en dispositivo %s\n", 
                   arg1, arg2 ? "presionado" : "soltado", dev->name);
            break;
            
        case 2: // Presionar Tecla
            // arg1 = KEY_A, KEY_B, etc., arg2 = 1 (press) o 0 (release)
            dev = find_keyboard_device(arg1);
            if (!dev) {
                printk(KERN_ERR "usac_control: No se encontró dispositivo de teclado que soporte keycode %d\n", arg1);
                return -ENODEV;
            }
            
            input_report_key(dev, arg1, arg2);
            input_sync(dev);
            
            printk(KERN_INFO "usac_control: Tecla %d %s en dispositivo %s\n", 
                   arg1, arg2 ? "presionada" : "soltada", dev->name);
            break;
            
        default:
            printk(KERN_ERR "usac_control: Tipo de operación inválido: %d\n", type);
            return -EINVAL;
    }
    
    return 0;
}