# Proyecto 1 - USACLinux: Escritorio Remoto Web
**Henry Quel - 202004071**

Este proyecto implementa un sistema de escritorio remoto basado en web para una versión personalizada del kernel de Linux (6.12.41). La solución completa incluye módulos de kernel, una API de servidor en C y un frontend web en Svelte.

---

## Arquitectura del Sistema

El sistema se compone de tres capas principales:

1.  **Kernel (Linux 6.12.41):** Modificado para incluir 6 nuevas llamadas al sistema (syscalls) que exponen la funcionalidad de monitoreo, seguridad y control.
2.  **Servidor API (C):** Un servidor web de alto rendimiento escrito en C (`api_server.c`) que utiliza `libmicrohttpd`. Este servidor actúa como el "programa de usuario API" que consume las syscalls y las expone a través de una API RESTful. También maneja la autenticación usando `PAM`.
3.  **Frontend (Svelte):** Una aplicación web moderna (`SvelteKit`) que consume la API en C y proporciona la interfaz gráfica al usuario.

---

## Parte 1: Instalación y Compilación del Kernel

Estos pasos describen cómo compilar el kernel modificado.

### 1.1. Descarga y Preparación del Kernel
Se descargan las fuentes del kernel 6.12.41 y se prepara el entorno.

```bash
# 1. Instalar dependencias de compilación
sudo apt install build-essential libncurses-dev bison flex libssl-dev libelf-dev ccache

# 2. Descargar y descomprimir
mkdir -p ~/src && cd ~/src
wget https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-6.12.41.tar.xz
tar -xf linux-6.12.41.tar.xz
cd linux-6.12.41
````

### 1.2. Aplicación de las Syscalls

Los archivos fuente de las nuevas syscalls se encuentran en la carpeta `kernel/syscalls_usac/` del código fuente.

  * `kernel/syscalls_usac/control.c`: Syscall `usac_control` (Mouse/Teclado).
  * `kernel/syscalls_usac/resources.c`: Syscalls `usac_get_ram_usage` y `usac_get_cpu_usage`.
  * `kernel/syscalls_usac/security.c`: Syscalls `usac_user_login` y `usac_user_logout`.
  * `kernel/syscalls_usac/screen_capture.c`: Syscall `usac_capture_screen`.

Para integrar los módulos, se modificaron 3 archivos del kernel:

1.  `kernel/Makefile`: Se añadió la línea `obj-y += syscalls_usac/`.
2.  `arch/x86/include/asm/syscalls.h`: Se añadieron los prototipos de las 6 nuevas syscalls.
3.  `arch/x86/entry/syscalls/syscall_64.tbl`: Se registraron las 6 syscalls (de la 548 a la 553).

### 1.3. Compilación del Kernel

Se utiliza la configuración actual del sistema como base y se compila.

```bash
# Exportar variables de entorno
export KSUF=HenryQ-202004071
export O=$HOME/linux-build-6.12.41-$KSUF
mkdir -p "$O"

# Usar configuración actual y aplicar defaults
cp -v /boot/config-$(uname -r) "$O/.config"
make O=$O olddefconfig

# Compilar
make O=$O CC="ccache gcc" -j"$(nproc)"

# Instalar
sudo make O=$O modules_install
sudo make O=$O install
```

Finalmente, reiniciar (`sudo reboot`) y seleccionar el kernel `HenryQ-202004071` en el menú de GRUB.

-----

## Parte 2: Configuración del Sistema

Antes de correr la API, el sistema debe ser configurado.

### Creación de Grupos y Usuarios

La API utiliza PAM y grupos del sistema para la seguridad.

```bash
# 1. Crear los grupos de seguridad
sudo groupadd remote_control
sudo groupadd remote_view

# 2. Crear el usuario 'admin' (que coincide con el del kernel)
sudo adduser admin
# (Se le debe asignar la contraseña 'sopes2_202004071')

# 3. Añadir el usuario a los grupos
sudo usermod -a -G remote_control admin
sudo usermod -a -G remote_view admin

# 4. Crear usuario adicional con permisos de solo vista
sudo adduser user1
# (Se le debe asignar la contraseña 'pass1')
sudo usermod -a -G remote_view user1
```

-----

## Parte 3: Compilación y Ejecución de la API (C)

El servidor API (`api_server.c`) es el puente entre el kernel y la web.

### 3.1. Instalación de Dependencias de la API

La API requiere `libmicrohttpd` (servidor web), `libjson-c` (parseo JSON) y `libpam` (autenticación).

```bash
sudo apt install libmicrohttpd-dev libjson-c-dev libpam0g-dev
```

### 3.2. Compilación

El servidor se compila enlazando las librerías requeridas:

```bash
gcc api_server.c -o api_server -lmicrohttpd -ljson-c -lpam
```

### 3.3. Ejecución

El servidor debe ejecutarse con `sudo` para poder acceder a las syscalls y a PAM.

```bash
sudo ./api_server
```

El servidor quedará corriendo en `http://0.0.0.0:5000`.

-----

## Parte 4: Ejecución del Frontend (Svelte)

El frontend es una aplicación SvelteKit.

### 4.1. Instalación de Dependencias

Se asume que `npm` está instalado.

```bash
# Entrar al directorio del frontend
cd ruta/al/frontend

# Instalar dependencias de Svelte
npm install
```

### 4.2. Ejecución

Se inicia el servidor de desarrollo de Svelte:

```bash
npm run dev
```

La aplicación web estará disponible en `http://localhost:5173`.

## Documentación de Syscalls Implementadas

A continuación, se detalla la implementación de cada una de las 6 llamadas al sistema personalizadas añadidas al kernel.

### 1\. Monitoreo de RAM

  * **Syscall:** `usac_get_ram_usage`
  * **Número:** `549`
  * **Prototipo (`arch/x86/include/asm/syscalls.h`):**
    ```c
    asmlinkage long sys_usac_get_ram_usage(int __user *ram_percentage);
    ```
  * **Entrada en Tabla (`arch/x86/entry/syscalls/syscall_64.tbl`):**
    ```
    549 common  usac_get_ram_usage  sys_usac_get_ram_usage
    ```
  * **Descripción:** Obtiene el uso actual de la memoria RAM del sistema. Calcula el porcentaje de RAM usada (total - libre) y lo copia a un puntero en el espacio de usuario.
  * **Fragmento Clave (`kernel/syscalls_usac/resources.c`):**
    ```c
    SYSCALL_DEFINE1(usac_get_ram_usage, int __user *, ram_percentage)
    {
        struct sysinfo si;
        unsigned long total_ram;
        unsigned long free_ram;
        unsigned long used_ram;
        int percentage;

        // 1. si_meminfo() es una función del kernel que llena la estructura sysinfo.
        si_meminfo(&si);

        // 2. Extraer los valores de la estructura (en páginas).
        total_ram = si.totalram;
        free_ram = si.freeram;
        used_ram = total_ram - free_ram;

        if (total_ram == 0) {
            return -EINVAL; // Evitar división por cero
        }

        // 3. Calcular el porcentaje.
        percentage = (int)(used_ram * 100 / total_ram);

        // 4. put_user() copia de forma segura el resultado del kernel
        //    al puntero de memoria del espacio de usuario.
        if (put_user(percentage, ram_percentage)) {
            return -EFAULT; // Error si el puntero es inválido
        }
        
        return 0; // Éxito
    }
    ```

-----

### 2\. Monitoreo de CPU

  * **Syscall:** `usac_get_cpu_usage`
  * **Número:** `550`
  * **Prototipo:**
    ```c
    asmlinkage long sys_usac_get_cpu_usage(int __user *cpu_percentage);
    ```
  * **Entrada en Tabla:**
    ```
    550 common  usac_get_cpu_usage  sys_usac_get_cpu_usage
    ```
  * **Descripción:** Calcula el porcentaje de uso promedio de todas las CPUs del sistema, sumando los tiempos de actividad (usuario, sistema, irq) y dividiéndolos por el tiempo total (actividad + inactividad).
  * **Fragmento Clave (`kernel/syscalls_usac/resources.c`):**
    ```c
    SYSCALL_DEFINE1(usac_get_cpu_usage, int __user *, cpu_percentage)
    {
        int cpu;
        u64 user_time = 0, nice_time = 0, system_time = 0, idle_time = 0;
        u64 iowait_time = 0, irq_time = 0, softirq_time = 0, steal_time = 0;
        u64 total_time, busy_time;
        int percentage;

        // 1. Iterar sobre todas las CPUs posibles (soporte SMP)
        for_each_possible_cpu(cpu) {
            // 2. Obtener las estadísticas para esa CPU
            struct kernel_cpustat *kcs = &kcpustat_cpu(cpu);
            
            // 3. Acumular los tiempos (en jiffies)
            user_time   += kcs->cpustat[CPUTIME_USER];
            nice_time   += kcs->cpustat[CPUTIME_NICE];
            system_time += kcs->cpustat[CPUTIME_SYSTEM];
            idle_time   += get_idle_time(kcs, cpu); // Usar helper del kernel
            iowait_time += kcs->cpustat[CPUTIME_IOWAIT];
            irq_time    += kcs->cpustat[CPUTIME_IRQ];
            softirq_time+= kcs->cpustat[CPUTIME_SOFTIRQ];
            steal_time  += kcs->cpustat[CPUTIME_STEAL];
        }

        // 4. Calcular tiempo ocupado vs tiempo total
        busy_time = user_time + nice_time + system_time + irq_time + softirq_time + steal_time;
        total_time = busy_time + idle_time + iowait_time;

        if (total_time == 0) return -EINVAL;

        percentage = (int)((busy_time * 100) / total_time);

        // 5. Copiar al espacio de usuario
        if (put_user(percentage, cpu_percentage)) {
            return -EFAULT;
        }

        return 0; // Éxito
    }
    ```

-----

### 3\. & 4. Gestión de Sesión (Login/Logout)

  * **Syscalls:** `usac_user_login` / `usac_user_logout`
  * **Números:** `551` / `552`
  * **Prototipos:**
    ```c
    asmlinkage long sys_usac_user_login(const char __user *username, const char __user *password);
    asmlinkage long sys_usac_user_logout(void);
    ```
  * **Entradas en Tabla:**
    ```
    551 common  usac_user_login   sys_usac_user_login
    552 common  usac_user_logout  sys_usac_user_logout
    ```
  * **Descripción:** Estas syscalls gestionan una sesión de usuario simple a nivel de kernel. `usac_user_login` verifica las credenciales contra una lista interna y activa un *flag* global. `usac_user_logout` resetea ese *flag*.
  * **Fragmento Clave (`kernel/syscalls_usac/security.c`):**
    ```c
    // Base de datos de usuarios interna del kernel
    static const struct usac_user user_database[] = {
        {"admin", "sopes2_202004071"},
        {"user1", "pass1"},
        {"user2", "pass2"}
    };
    #define NUM_USERS (sizeof(user_database) / sizeof(struct usac_user))

    // Flag de estado de sesión
    static int user_is_logged_in = 0;

    SYSCALL_DEFINE2(usac_user_login, const char __user *, username, const char __user *, password)
    {
        char kern_user[32], kern_pass[32];
        int i;

        // 1. Rechazar si ya hay una sesión
        if (user_is_logged_in) {
            return 1; // Ya hay una sesión
        }

        // 2. Copiar credenciales desde el espacio de usuario
        if (strncpy_from_user(kern_user, username, sizeof(kern_user)) < 0 ||
            strncpy_from_user(kern_pass, password, sizeof(kern_pass)) < 0) {
            return -EFAULT;
        }

        // 3. Validar contra la base de datos interna
        for (i = 0; i < NUM_USERS; i++) {
            if (strcmp(kern_user, user_database[i].username) == 0 &&
                strcmp(kern_pass, user_database[i].password) == 0) {
                
                user_is_logged_in = 1; // ¡Éxito! Activar flag
                return 0; // Éxito
            }
        }
        return -EINVAL; // Credenciales inválidas
    }

    SYSCALL_DEFINE0(usac_user_logout)
    {
        // Simplemente resetea el flag
        user_is_logged_in = 0;
        return 0;
    }
    ```

-----

### 5\. Control Remoto (Mouse y Teclado)

  * **Syscall:** `usac_control`
  * **Número:** `548`
  * **Prototipo:**
    ```c
    asmlinkage long sys_usac_control(int type, int arg1, int arg2);
    ```
  * **Entrada en Tabla:**
    ```
    548 common  usac_control      sys_usac_control
    ```
  * **Descripción:** Inyecta eventos de entrada (mouse/teclado) en los dispositivos físicos existentes. `type` define la acción (0=Mover, 1=Clic, 2=Tecla), `arg1` y `arg2` definen los valores (ej. `REL_X`, `BTN_LEFT`, `KEY_A`).
  * **Fragmento Clave (`kernel/syscalls_usac/control.c`):**
    ```c
    // Accede a la lista de dispositivos de entrada registrados
    extern struct list_head input_dev_list;

    // Función auxiliar para encontrar el mouse físico
    static struct input_dev *find_mouse_device(void)
    {
        struct input_dev *dev;
        // Itera sobre todos los dispositivos...
        list_for_each_entry(dev, &input_dev_list, node) {
            // ...y busca uno que reporte movimiento relativo (un mouse)
            if (test_bit(EV_REL, dev->evbit) &&
                test_bit(REL_X, dev->relbit) &&
                test_bit(REL_Y, dev->relbit)) {
                return dev;
            }
        }
        return NULL;
    }
    // (Existen funciones similares para buscar teclado y botones)

    SYSCALL_DEFINE3(usac_control, int, type, int, arg1, int, arg2)
    {
        struct input_dev *dev = NULL;
        
        switch (type) {
            case 0: // Mover Mouse
                dev = find_mouse_device();
                if (!dev) return -ENODEV;
                // 1. Reportar movimiento relativo en X
                input_report_rel(dev, REL_X, arg1);
                // 2. Reportar movimiento relativo en Y
                input_report_rel(dev, REL_Y, arg2);
                break;
                
            case 1: // Clic del Mouse
            case 2: // Presionar Tecla
                dev = find_mouse_button_device(arg1); // Reutilizable para teclas
                if (!dev) dev = find_keyboard_device(arg1);
                if (!dev) return -ENODEV;
                // 1. Reportar estado de tecla/botón (arg1=KEY_A, arg2=1 (press))
                input_report_key(dev, arg1, arg2);
                break;
            default:
                return -EINVAL;
        }
        
        // 3. Sincronizar eventos para que el SO los procese
        input_sync(dev);
        return 0;
    }
    ```

-----

### 6\. Captura de Pantalla

  * **Syscall:** `usac_capture_screen`
  * **Número:** `553`
  * **Prototipo:**
    ```c
    asmlinkage long sys_usac_capture_screen(struct screen_capture_info __user *user_info);
    ```
  * **Entrada en Tabla:**
    ```
    553 common  usac_capture_screen sys_usac_capture_screen
    ```
  * **Descripción:** Lee los datos crudos del *framebuffer* (`/dev/fb0`) y los copia a un buffer en el espacio de usuario. Utiliza un patrón de dos llamadas: la primera (con `buffer=NULL`) obtiene las dimensiones, y la segunda (con un buffer válido) obtiene los datos.
  * **Fragmento Clave (`kernel/syscalls_usac/screen_capture.c`):**
    ```c
    // Accede al array de framebuffers registrados
    extern struct fb_info *registered_fb[FB_MAX];
    extern int num_registered_fb;

    SYSCALL_DEFINE1(usac_capture_screen, struct screen_capture_info __user *, user_info)
    {
        struct fb_info *fb_info;
        struct screen_capture_info info;
        unsigned long fb_size;

        // 1. Bloquear la consola para un acceso seguro al fb
        console_lock();
        
        if (num_registered_fb < 1 || !registered_fb[0]) {
            console_unlock();
            return -ENODEV; // No se encontró fb0
        }
        fb_info = registered_fb[0]; // Usar el primer framebuffer

        // 2. Copiar la struct desde el usuario
        if (copy_from_user(&info, user_info, sizeof(info))) {
            console_unlock();
            return -EFAULT;
        }

        // 3. Llenar la info con los datos reales del dispositivo
        info.width = fb_info->var.xres;
        info.height = fb_info->var.yres;
        info.bpp = fb_info->var.bits_per_pixel;
        info.stride = fb_info->fix.line_length;
        fb_size = info.height * info.stride;
        info.buffer_size = fb_size;

        // 4. Si el buffer de usuario es NULL, solo querían la info
        if (info.buffer) {
             // 5. Si el buffer no es NULL, copiar los datos
             // (Se usa un buffer temporal vmalloc/memcpy/copy_to_user)
             void *kernel_buffer = vzalloc(fb_size);
             if (!kernel_buffer) {
                 console_unlock();
                 return -ENOMEM;
             }
             // Copiar desde el dispositivo al buffer temporal
             memcpy(kernel_buffer, fb_info->screen_base, fb_size);
             // Copiar del buffer temporal al espacio de usuario
             if (copy_to_user(info.buffer, kernel_buffer, fb_size)) {
                 vfree(kernel_buffer);
                 console_unlock();
                 return -EFAULT;
             }
             vfree(kernel_buffer);
        }

        console_unlock();

        // 6. Copiar la info (con width, height, etc.) de vuelta al usuario
        if (copy_to_user(user_info, &info, sizeof(info))) {
            return -EFAULT;
        }

        return 0;
    }
    ```
    