#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <microhttpd.h>
#include <json-c/json.h>
#include <security/pam_appl.h>
#include <grp.h>
#include <stdint.h>

static void add_cors_headers(struct MHD_Response *response)
{
    // Permite peticiones desde cualquier origen
    MHD_add_response_header(response, "Access-Control-Allow-Origin", "*");
    // Permite los métodos comunes
    MHD_add_response_header(response, "Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    // Permite headers como Content-Type
    MHD_add_response_header(response, "Access-Control-Allow-Headers", "Content-Type");
    // Permite que el frontend lea headers personalizados
    MHD_add_response_header(response, "Access-Control-Expose-Headers",
                            "X-Screen-Width, X-Screen-Height, X-Screen-Bpp, X-Screen-Stride");
}

// --- CONFIGURACIÓN ---
#define PORT 5000

// --- SYSCALLS ---
#define SYS_USAC_CONTROL 548
#define SYS_USAC_RAM 549
#define SYS_USAC_CPU 550
#define SYS_USAC_LOGIN 551
#define SYS_USAC_LOGOUT 552
#define SYS_USAC_CAPTURE 553

// --- STRUCT PARA CAPTURA DE PANTALLA ---
struct screen_capture_info
{
    uint32_t width;
    uint32_t height;
    uint32_t bpp;
    uint32_t stride;
    uint64_t buffer_size;
    void *buffer;
};

// ===================== PAM =====================
static int pam_conversation(int num_msg, const struct pam_message **msg,
                            struct pam_response **resp, void *appdata_ptr)
{
    struct pam_response *responses = calloc(num_msg, sizeof(struct pam_response));
    if (!responses)
        return PAM_BUF_ERR;

    *resp = responses;

    for (int i = 0; i < num_msg; i++)
    {
        if (msg[i]->msg_style == PAM_PROMPT_ECHO_OFF)
        {
            const char *password = (const char *)appdata_ptr;
            if (!password)
                return PAM_CONV_ERR;
            responses[i].resp = strdup(password);
        }
        else
        {
            return PAM_CONV_ERR;
        }
    }
    return PAM_SUCCESS;
}

static int check_pam(const char *username, const char *password)
{
    pam_handle_t *pamh = NULL;
    int retval;
    struct pam_conv conv = {pam_conversation, (void *)password};

    retval = pam_start("login", username, &conv, &pamh);
    if (retval != PAM_SUCCESS)
    {
        fprintf(stderr, "PAM start error: %d\n", retval);
        return 1;
    }

    retval = pam_authenticate(pamh, 0);
    if (retval == PAM_SUCCESS)
        retval = pam_acct_mgmt(pamh, 0);

    pam_end(pamh, retval);
    return (retval == PAM_SUCCESS) ? 0 : 1;
}

// ===================== GRUPOS =====================
static int check_group(const char *username, const char *groupname)
{
    struct group *grp = getgrnam(groupname);
    if (!grp)
        return 0;

    for (char **member = grp->gr_mem; *member; member++)
        if (strcmp(*member, username) == 0)
            return 1;

    return 0;
}

// ===================== HTTP SERVER =====================
struct ConnectionInfo
{
    char *data;
};

// --- MANEJADOR DE PETICIONES (CON CORS Y BINARIO) ---
static enum MHD_Result answer_to_connection(void *cls, struct MHD_Connection *connection,
                                            const char *url, const char *method,
                                            const char *version, const char *upload_data,
                                            size_t *upload_data_size, void **con_cls)
{
    struct ConnectionInfo *con_info = *con_cls;
    struct MHD_Response *response;
    const char *json_to_send = NULL;
    char response_buffer[512];
    int http_status = MHD_HTTP_OK;
    enum MHD_Result ret;

    if (strcmp(method, "POST") == 0)
    {
        if (con_info == NULL)
        {
            con_info = calloc(1, sizeof(struct ConnectionInfo));
            con_info->data = calloc(1, 4096);
            *con_cls = con_info;
            return MHD_YES;
        }

        if (*upload_data_size != 0)
        {
            strncat(con_info->data, upload_data, *upload_data_size);
            *upload_data_size = 0;
            return MHD_YES;
        }
    }

    // --- LOGIN ---
    if (strcmp(method, "POST") == 0 && strcmp(url, "/login") == 0)
    {
        struct json_object *parsed_json = json_tokener_parse(con_info->data);
        if (!parsed_json)
        {
            json_to_send = "{\"error\": \"JSON malformado\"}";
            response = MHD_create_response_from_buffer(strlen(json_to_send), (void *)json_to_send, MHD_RESPMEM_PERSISTENT);
            MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
            add_cors_headers(response);
            http_status = MHD_HTTP_BAD_REQUEST;
        }
        else
        {
            struct json_object *j_user, *j_pass;
            const char *username = NULL, *password = NULL;

            if (json_object_object_get_ex(parsed_json, "username", &j_user) &&
                json_object_object_get_ex(parsed_json, "password", &j_pass))
            {
                username = json_object_get_string(j_user);
                password = json_object_get_string(j_pass);

                if (check_pam(username, password) != 0)
                {
                    sprintf(response_buffer, "{\"error\": \"Credenciales inválidas (PAM)\"}");
                    http_status = MHD_HTTP_UNAUTHORIZED;
                }
                else
                {
                    const char *role = NULL;
                    if (check_group(username, "remote_control"))
                        role = "control";
                    else if (check_group(username, "remote_view"))
                        role = "view";
                    else
                    {
                        sprintf(response_buffer, "{\"error\": \"Usuario no autorizado (grupos)\"}");
                        http_status = MHD_HTTP_FORBIDDEN;
                        role = NULL;
                    }

                    if (role)
                    {
                        long syscall_res = syscall(SYS_USAC_LOGIN, username, password);
                        if (syscall_res == 0)
                            sprintf(response_buffer, "{\"message\": \"Bienvenido %s\", \"role\": \"%s\"}", username, role);
                        else if (syscall_res == 1)
                        {
                            sprintf(response_buffer, "{\"error\": \"Ya existe una sesión activa\"}");
                            http_status = MHD_HTTP_CONFLICT;
                        }
                        else
                        {
                            sprintf(response_buffer, "{\"error\": \"Credenciales inválidas (kernel)\"}");
                            http_status = MHD_HTTP_UNAUTHORIZED;
                        }
                    }
                }
            }
            else
            {
                sprintf(response_buffer, "{\"error\": \"JSON debe tener 'username' y 'password'\"}");
                http_status = MHD_HTTP_BAD_REQUEST;
            }

            json_to_send = response_buffer;
            response = MHD_create_response_from_buffer(strlen(json_to_send), (void *)json_to_send, MHD_RESPMEM_MUST_COPY);
            MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
            add_cors_headers(response);
            json_object_put(parsed_json);
        }
    }

    // --- LOGOUT ---
    else if (strcmp(method, "POST") == 0 && strcmp(url, "/logout") == 0)
    {
        syscall(SYS_USAC_LOGOUT);
        json_to_send = "{\"message\": \"Sesión cerrada\"}";
        response = MHD_create_response_from_buffer(strlen(json_to_send), (void *)json_to_send, MHD_RESPMEM_PERSISTENT);
        MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
        add_cors_headers(response);
    }

    // --- CONTROL ---
    else if (strcmp(method, "POST") == 0 && strcmp(url, "/control") == 0)
    {
        struct json_object *parsed_json = json_tokener_parse(con_info->data);
        if (!parsed_json)
        {
            json_to_send = "{\"error\": \"JSON malformado\"}";
            response = MHD_create_response_from_buffer(strlen(json_to_send), (void *)json_to_send, MHD_RESPMEM_MUST_COPY);
            MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
            add_cors_headers(response);
            http_status = MHD_HTTP_BAD_REQUEST;
        }
        else
        {
            struct json_object *j_type, *j_arg1, *j_arg2;
            int type, arg1, arg2;

            if (json_object_object_get_ex(parsed_json, "type", &j_type) &&
                json_object_object_get_ex(parsed_json, "arg1", &j_arg1) &&
                json_object_object_get_ex(parsed_json, "arg2", &j_arg2))
            {
                type = json_object_get_int(j_type);
                arg1 = json_object_get_int(j_arg1);
                arg2 = json_object_get_int(j_arg2);

                long syscall_res = syscall(SYS_USAC_CONTROL, type, arg1, arg2);
                if (syscall_res == 0)
                    sprintf(response_buffer, "{\"status\": \"Comando ejecutado\", \"type\": %d}", type);
                else
                {
                    sprintf(response_buffer, "{\"error\": \"Error en syscall de control\"}");
                    http_status = MHD_HTTP_INTERNAL_SERVER_ERROR;
                }
            }
            else
            {
                sprintf(response_buffer, "{\"error\": \"JSON debe tener 'type', 'arg1', y 'arg2'\"}");
                http_status = MHD_HTTP_BAD_REQUEST;
            }

            json_to_send = response_buffer;
            response = MHD_create_response_from_buffer(strlen(json_to_send), (void *)json_to_send, MHD_RESPMEM_MUST_COPY);
            MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
            add_cors_headers(response);
            json_object_put(parsed_json);
        }
    }

    // --- RAM ---
    else if (strcmp(method, "GET") == 0 && strcmp(url, "/stats/ram") == 0)
    {
        int percentage = 0;
        long result = syscall(SYS_USAC_RAM, &percentage);
        if (result == 0)
            sprintf(response_buffer, "{\"ram_percentage\": %d}", percentage);
        else
        {
            sprintf(response_buffer, "{\"error\": \"Error en syscall de RAM\"}");
            http_status = MHD_HTTP_INTERNAL_SERVER_ERROR;
        }
        json_to_send = response_buffer;
        response = MHD_create_response_from_buffer(strlen(json_to_send), (void *)json_to_send, MHD_RESPMEM_MUST_COPY);
        MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
        add_cors_headers(response);
    }

    // --- CPU ---
    else if (strcmp(method, "GET") == 0 && strcmp(url, "/stats/cpu") == 0)
    {
        int percentage = 0;
        long result = syscall(SYS_USAC_CPU, &percentage);
        if (result == 0)
            sprintf(response_buffer, "{\"cpu_percentage\": %d}", percentage);
        else
        {
            sprintf(response_buffer, "{\"error\": \"Error en syscall de CPU\"}");
            http_status = MHD_HTTP_INTERNAL_SERVER_ERROR;
        }
        json_to_send = response_buffer;
        response = MHD_create_response_from_buffer(strlen(json_to_send), (void *)json_to_send, MHD_RESPMEM_MUST_COPY);
        MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
        add_cors_headers(response);
    }

    // --- SCREEN (BINARIO) ---
    else if (strcmp(method, "GET") == 0 && strcmp(url, "/screen") == 0)
    {
        struct screen_capture_info info;
        memset(&info, 0, sizeof(info));

        if (syscall(SYS_USAC_CAPTURE, &info) != 0)
        {
            sprintf(response_buffer, "{\"error\": \"Error en syscall (info)\"}");
            response = MHD_create_response_from_buffer(strlen(response_buffer), response_buffer, MHD_RESPMEM_MUST_COPY);
            http_status = MHD_HTTP_INTERNAL_SERVER_ERROR;
            MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
            add_cors_headers(response);
        }
        else
        {
            void *image_buffer = malloc(info.buffer_size);
            if (!image_buffer)
            {
                sprintf(response_buffer, "{\"error\": \"No se pudo asignar memoria\"}");
                response = MHD_create_response_from_buffer(strlen(response_buffer), response_buffer, MHD_RESPMEM_MUST_COPY);
                http_status = MHD_HTTP_INTERNAL_SERVER_ERROR;
                MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
                add_cors_headers(response);
            }
            else
            {
                info.buffer = image_buffer;

                if (syscall(SYS_USAC_CAPTURE, &info) != 0)
                {
                    sprintf(response_buffer, "{\"error\": \"Error en syscall (datos)\"}");
                    response = MHD_create_response_from_buffer(strlen(response_buffer), response_buffer, MHD_RESPMEM_MUST_COPY);
                    http_status = MHD_HTTP_INTERNAL_SERVER_ERROR;
                    MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
                    add_cors_headers(response);
                    free(image_buffer);
                }
                else
                {
                    response = MHD_create_response_from_buffer(info.buffer_size, image_buffer, MHD_RESPMEM_MUST_FREE);
                    char header_buf[64];
                    sprintf(header_buf, "%u", info.width);
                    MHD_add_response_header(response, "X-Screen-Width", header_buf);
                    sprintf(header_buf, "%u", info.height);
                    MHD_add_response_header(response, "X-Screen-Height", header_buf);
                    sprintf(header_buf, "%u", info.bpp);
                    MHD_add_response_header(response, "X-Screen-Bpp", header_buf);
                    sprintf(header_buf, "%u", info.stride);
                    MHD_add_response_header(response, "X-Screen-Stride", header_buf);
                    MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/octet-stream");
                    add_cors_headers(response);
                }
            }
        }
    }

    // --- MANEJO DE PREFLIGHT (CORS) ---
    else if (strcmp(method, "OPTIONS") == 0)
    {
        http_status = MHD_HTTP_OK;
        response = MHD_create_response_from_buffer(0, NULL, MHD_RESPMEM_PERSISTENT);
        add_cors_headers(response);
    }

    else
    {
        json_to_send = "{\"error\": \"Ruta no encontrada\"}";
        response = MHD_create_response_from_buffer(strlen(json_to_send), (void *)json_to_send, MHD_RESPMEM_PERSISTENT);
        MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, "application/json");
        add_cors_headers(response);
        http_status = MHD_HTTP_NOT_FOUND;
    }

    ret = MHD_queue_response(connection, http_status, response);
    MHD_destroy_response(response);

    if (con_info)
    {
        free(con_info->data);
        free(con_info);
    }
    *con_cls = NULL;
    return ret;
}

// ===================== MAIN =====================
int main()
{
    struct MHD_Daemon *daemon;
    printf("Iniciando servidor HTTP en puerto %d...\n", PORT);

    daemon = MHD_start_daemon(MHD_USE_SELECT_INTERNALLY, PORT, NULL, NULL,
                              &answer_to_connection, NULL, MHD_OPTION_END);

    if (!daemon)
    {
        fprintf(stderr, "Error al iniciar el servidor.\n");
        return 1;
    }

    printf("Servidor corriendo en http://127.0.0.1:%d\n", PORT);
    printf("Presiona ENTER para detenerlo.\n");
    getchar();

    MHD_stop_daemon(daemon);
    printf("Servidor detenido.\n");
    return 0;
}
