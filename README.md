# Manual de Usuario - USACLinux: Escritorio Remoto Web

Esta guía explica cómo utilizar la aplicación de escritorio remoto.

## 1. Requisitos Previos

* Poseer un nombre de usuario y contraseña válidos en el sistema Linux anfitrión.
* Pertenecer al grupo `remote_view` o `remote_control`.

## 2. Inicio de Sesión

1.  Abra la aplicación Svelte (ej. `http://localhost:5173`) en su navegador.
2.  Ingrese su nombre de usuario y contraseña del sistema Linux.
3.  Haga clic en "Iniciar Sesión".

![Imagen de la pantalla de Login](./docs/login.png)

## 3. El Dashboard

Una vez iniciada la sesión, verá el dashboard principal. La funcionalidad disponible depende de sus permisos.

![Imagen del Dashboard completo](./docs/dashboard.png)

### 3.1. Funcionalidad (Todos los Usuarios)

Cualquier usuario logueado (en `remote_view` o `remote_control`) puede:

* **Ver Estadísticas:** Monitorear el uso de RAM y CPU del sistema remoto en tiempo real.
* **Ver Escritorio:** Ver una transmisión en vivo del escritorio remoto (actualizada a 1 FPS).
* **Cerrar Sesión:** Hacer clic en el botón "Cerrar Sesión" para terminar la conexión.

### 3.2. Funcionalidad de Control (Solo `remote_control`)

Los usuarios que pertenecen al grupo `remote_control` tendrán acceso a las siguientes funciones avanzadas:

* **Control de Mouse:** Al mover el cursor sobre la pantalla del escritorio remoto, el cursor del sistema anfitrión se moverá en consecuencia.
* **Clics de Mouse:** Los clics izquierdo, derecho y central se transmiten directamente al sistema remoto.
* **Control de Teclado:** Al hacer clic en la pantalla remota, su teclado se "conectará". Todas las teclas presionadas se enviarán al sistema remoto.
* **Panel de Control Manual:**  Un panel adicional con botones para acciones específicas:
    - **Mover mouse a posición:** Ingresar coordenadas X e Y para mover el cursor del mouse a una posición exacta.
    - **Clics específicos:** Botones para clic izquierdo, derecho y central.
    - **Enviar tecla específica:** Ingresar un carácter o código de tecla para enviarlo al sistema remoto.

Si un usuario pertenece solo a `remote_view`, estas opciones de control estarán ocultas o deshabilitadas.