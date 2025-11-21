#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/uaccess.h> // Para copy_from_user

// Definimos una estructura para nuestros usuarios
struct usac_user {
    char username[32];
    char password[32];
};

// Lista de usuarios "hardcodeada" para el proyecto
// Puedes añadir más usuarios aquí si lo deseas
static const struct usac_user user_database[] = {
    {"admin", "sopes2_202004071"},
    {"user1", "pass1"},
    {"user2", "pass2"}
};
#define NUM_USERS (sizeof(user_database) / sizeof(struct usac_user))

// Variable global para mantener el estado de la sesión (0 = no logueado, 1 = logueado)
static int user_is_logged_in = 0;


/*
 * Syscall para iniciar sesión.
 * Recibe un puntero a un string (username) y otro a un string (password).
 * Devuelve 0 en éxito, 1 si ya hay sesión, -EINVAL si las credenciales son incorrectas.
*/
SYSCALL_DEFINE2(usac_user_login, const char __user *, username, const char __user *, password)
{
    char kern_user[32];
    char kern_pass[32];
    int i;

    if (user_is_logged_in) {
        printk(KERN_WARNING "USACLinux - Intento de login mientras ya hay una sesión activa.\n");
        return 1; // Ya hay una sesión
    }

    // Copiamos los datos de forma segura desde el espacio de usuario al kernel
    if (strncpy_from_user(kern_user, username, sizeof(kern_user)) < 0 ||
        strncpy_from_user(kern_pass, password, sizeof(kern_pass)) < 0) {
        return -EFAULT; // Dirección de memoria inválida
    }

    // Buscamos al usuario en nuestra "base de datos"
    for (i = 0; i < NUM_USERS; i++) {
        if (strcmp(kern_user, user_database[i].username) == 0 &&
            strcmp(kern_pass, user_database[i].password) == 0) {

            user_is_logged_in = 1; // Marcamos como logueado
            printk(KERN_INFO "USACLinux - Usuario '%s' ha iniciado sesión.\n", kern_user);
            return 0; // Éxito
        }
    }

    printk(KERN_WARNING "USACLinux - Intento de login fallido para el usuario '%s'.\n", kern_user);
    return -EINVAL; // Credenciales inválidas
}

/*
 * Syscall para cerrar sesión.
 * No recibe argumentos.
 * Devuelve 0 siempre.
*/
SYSCALL_DEFINE0(usac_user_logout)
{
    if (user_is_logged_in) {
        printk(KERN_INFO "USACLinux - Sesión cerrada.\n");
        user_is_logged_in = 0;
    }
    return 0;
}