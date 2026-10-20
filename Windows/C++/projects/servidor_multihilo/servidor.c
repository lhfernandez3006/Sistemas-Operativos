/*
 * servidor.c - Sala de chat concurrente (TCP + HTTP) para Windows
 * Sistemas Operativos - UNINTEP
 *
 * Puerto TCP  7071 : chat por lineas (cliente.c / netcat)
 * Puerto HTTP 9090 : GET /mensajes (JSON) y POST /enviar (para index.html)
 *
 * Compilar (MinGW): gcc servidor.c -o servidor.exe -lws2_32
 */
#define _WIN32_WINNT 0x0601
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#pragma comment(lib, "ws2_32.lib") /* MSVC; en GCC usar -lws2_32 */

/* ---------------- Parametros del servidor ---------------- */
#define PUERTO_TCP        7071
#define PUERTO_HTTP       9090
#define MAX_CLIENTES      10     /* conexiones TCP simultaneas */
#define MAX_HTTP_ACTIVOS  32     /* peticiones HTTP simultaneas */
#define TAM_BUFFER        1024
#define TAM_PETICION      4096
#define TAM_NOMBRE        32
#define TAM_TEXTO         512
#define MAX_HISTORIAL     100

typedef struct {
    char usuario[TAM_NOMBRE];
    char texto[TAM_TEXTO];
} Mensaje;

/* ---------------- Recursos compartidos ---------------- */
static SOCKET clientes[MAX_CLIENTES];
static int totalClientes = 0;
static CRITICAL_SECTION mutexClientes;      /* protege clientes[] y totalClientes */

static Mensaje historial[MAX_HISTORIAL];
static int totalHistorial = 0;
static CRITICAL_SECTION mutexHistorial;     /* protege historial[] y totalHistorial */

static volatile LONG httpActivos = 0;       /* se modifica con Interlocked */

static SOCKET sockTCP  = INVALID_SOCKET;
static SOCKET sockHTTP = INVALID_SOCKET;

/* ---------------- Utilidades de texto ---------------- */

/* Reemplaza caracteres de control por espacios (evita romper lineas y JSON). */
static void LimpiarTexto(char *s)
{
    for (; *s; s++) {
        if ((unsigned char)*s < 32) *s = ' ';
    }
}

static int EsVacio(const char *s)
{
    for (; *s; s++) {
        if (!isspace((unsigned char)*s)) return 0;
    }
    return 1;
}

static void CopiarSeguro(char *destino, size_t tam, const char *origen)
{
    strncpy(destino, origen, tam - 1);
    destino[tam - 1] = '\0';
}

/* Escribe en 'out' la cadena escapada para JSON. Devuelve los bytes escritos. */
static size_t EscaparJson(const char *in, char *out)
{
    size_t n = 0;
    for (; *in; in++) {
        unsigned char c = (unsigned char)*in;
        if (c == '"') {
            out[n++] = '\\'; out[n++] = '"';
        } else if (c == '\\') {
            out[n++] = '\\'; out[n++] = '\\';
        } else if (c < 0x20) {
            n += (size_t)sprintf(out + n, "\\u%04x", c);
        } else {
            out[n++] = (char)c;
        }
    }
    out[n] = '\0';
    return n;
}

/* Busca "clave":"valor" dentro de un JSON sencillo. Devuelve 1 si lo encontro. */
static int ExtraerCampoJson(const char *json, const char *clave, char *destino, size_t tam)
{
    char patron[48];
    const char *p;
    size_t n = 0;

    snprintf(patron, sizeof(patron), "\"%s\"", clave);
    p = strstr(json, patron);
    if (!p) return 0;
    p += strlen(patron);
    while (isspace((unsigned char)*p)) p++;
    if (*p != ':') return 0;
    p++;
    while (isspace((unsigned char)*p)) p++;
    if (*p != '"') return 0;
    p++;

    while (*p && *p != '"' && n < tam - 1) {
        if (*p == '\\' && p[1] != '\0') {
            p++;
            if (*p == 'u') {                       /* \uXXXX: se omite como '?' */
                int k = 0;
                while (k < 4 && isxdigit((unsigned char)p[1])) { p++; k++; }
                destino[n++] = '?';
            } else if (*p == 'n' || *p == 'r' || *p == 't') {
                destino[n++] = ' ';
            } else {
                destino[n++] = *p;                 /* \" \\ \/ */
            }
            p++;
        } else {
            destino[n++] = *p++;
        }
    }
    destino[n] = '\0';
    return 1;
}

/* ---------------- Lista de clientes TCP (sincronizada) ---------------- */

static int AgregarCliente(SOCKET s)
{
    int ok = 0;
    EnterCriticalSection(&mutexClientes);
    if (totalClientes < MAX_CLIENTES) {
        clientes[totalClientes++] = s;
        ok = 1;
    }
    LeaveCriticalSection(&mutexClientes);
    return ok;
}

static void QuitarCliente(SOCKET s)
{
    EnterCriticalSection(&mutexClientes);
    for (int i = 0; i < totalClientes; i++) {
        if (clientes[i] == s) {
            clientes[i] = clientes[totalClientes - 1];
            totalClientes--;
            break;
        }
    }
    LeaveCriticalSection(&mutexClientes);
}

/* Envia una linea a todos los clientes TCP, menos al 'excluido'. */
static void DifundirTCP(const char *linea, SOCKET excluido)
{
    EnterCriticalSection(&mutexClientes);
    for (int i = 0; i < totalClientes; i++) {
        if (clientes[i] != excluido) {
            send(clientes[i], linea, (int)strlen(linea), 0);
        }
    }
    LeaveCriticalSection(&mutexClientes);
}

/* ---------------- Historial de mensajes (sincronizado) ---------------- */

static void GuardarMensaje(const char *usuario, const char *texto)
{
    EnterCriticalSection(&mutexHistorial);
    if (totalHistorial == MAX_HISTORIAL) {          /* descarta el mas antiguo */
        memmove(&historial[0], &historial[1], sizeof(Mensaje) * (MAX_HISTORIAL - 1));
        totalHistorial--;
    }
    CopiarSeguro(historial[totalHistorial].usuario, TAM_NOMBRE, usuario);
    CopiarSeguro(historial[totalHistorial].texto, TAM_TEXTO, texto);
    totalHistorial++;
    LeaveCriticalSection(&mutexHistorial);
}

/* Guarda en el historial y difunde a los clientes TCP. */
static void PublicarMensaje(const char *usuario, const char *texto, SOCKET excluido)
{
    char linea[TAM_NOMBRE + TAM_TEXTO + 8];

    GuardarMensaje(usuario, texto);
    snprintf(linea, sizeof(linea), "[%s] %s\r\n", usuario, texto);
    printf("[SALA] [%s] %s\n", usuario, texto);
    DifundirTCP(linea, excluido);
}

/* Construye el JSON del historial. El llamador debe hacer free(). */
static char *ConstruirJsonHistorial(void)
{
    size_t cap = (size_t)MAX_HISTORIAL * ((TAM_NOMBRE + TAM_TEXTO) * 6 + 48) + 8;
    char *json = (char *)malloc(cap);
    size_t pos = 0;

    if (!json) return NULL;
    json[pos++] = '[';

    EnterCriticalSection(&mutexHistorial);
    for (int i = 0; i < totalHistorial; i++) {
        if (i > 0) json[pos++] = ',';
        pos += (size_t)sprintf(json + pos, "{\"usuario\":\"");
        pos += EscaparJson(historial[i].usuario, json + pos);
        pos += (size_t)sprintf(json + pos, "\",\"texto\":\"");
        pos += EscaparJson(historial[i].texto, json + pos);
        json[pos++] = '"';
        json[pos++] = '}';
    }
    LeaveCriticalSection(&mutexHistorial);

    json[pos++] = ']';
    json[pos] = '\0';
    return json;
}

/* ---------------- Hilo por cliente TCP (puerto 7070) ---------------- */

static DWORD WINAPI AtenderCliente(LPVOID param)
{
    SOCKET s = *(SOCKET *)param;
    char buffer[TAM_BUFFER];
    char linea[TAM_TEXTO];
    char usuario[TAM_NOMBRE] = "";
    char aviso[TAM_NOMBRE + 64];
    int largo = 0, tieneNombre = 0, n;
    const char *saludo = "=== Sala de chat SO (TCP) ===\r\nEscribe tu apodo y presiona Enter:\r\n";

    free(param);
    send(s, saludo, (int)strlen(saludo), 0);

    while ((n = recv(s, buffer, TAM_BUFFER - 1, 0)) > 0) {
        for (int i = 0; i < n; i++) {
            char c = buffer[i];
            if (c == '\n') {                        /* fin de linea: procesar */
                linea[largo] = '\0';
                largo = 0;
                LimpiarTexto(linea);
                if (EsVacio(linea)) continue;

                if (!tieneNombre) {
                    CopiarSeguro(usuario, TAM_NOMBRE, linea);
                    tieneNombre = 1;
                    snprintf(aviso, sizeof(aviso), "Listo, %s. Ya puedes escribir.\r\n", usuario);
                    send(s, aviso, (int)strlen(aviso), 0);
                    snprintf(aviso, sizeof(aviso), "%s entro a la sala", usuario);
                    PublicarMensaje("Sistema", aviso, s);
                } else {
                    PublicarMensaje(usuario, linea, s);
                }
            } else if (c != '\r' && largo < TAM_TEXTO - 1) {
                linea[largo++] = c;                 /* respeta el limite del buffer */
            }
        }
    }

    /* Desconexion (normal o abrupta): se retira de la lista antes de cerrar */
    QuitarCliente(s);
    closesocket(s);
    if (tieneNombre) {
        snprintf(aviso, sizeof(aviso), "%s salio de la sala", usuario);
        PublicarMensaje("Sistema", aviso, INVALID_SOCKET);
    }
    return 0;
}

static DWORD WINAPI HiloServidorTCP(LPVOID param)
{
    (void)param;
    for (;;) {
        struct sockaddr_in dir;
        int largoDir = sizeof(dir);
        SOCKET c = accept(sockTCP, (struct sockaddr *)&dir, &largoDir);
        SOCKET *arg;
        HANDLE h;

        if (c == INVALID_SOCKET) {
            printf("[TCP] accept fallo: %d\n", WSAGetLastError());
            Sleep(100);
            continue;
        }
        printf("[TCP] Conexion desde %s:%d\n", inet_ntoa(dir.sin_addr), ntohs(dir.sin_port));

        if (!AgregarCliente(c)) {
            const char *lleno = "Sala llena. Intenta mas tarde.\r\n";
            send(c, lleno, (int)strlen(lleno), 0);
            closesocket(c);
            printf("[TCP] Conexion rechazada: maximo de %d clientes\n", MAX_CLIENTES);
            continue;
        }

        arg = (SOCKET *)malloc(sizeof(SOCKET));
        if (!arg) { QuitarCliente(c); closesocket(c); continue; }
        *arg = c;

        h = CreateThread(NULL, 0, AtenderCliente, arg, 0, NULL);
        if (!h) { free(arg); QuitarCliente(c); closesocket(c); continue; }
        CloseHandle(h);                             /* no se necesita el handle */
    }
    return 0;
}

/* ---------------- Servidor HTTP embebido (puerto 9090) ---------------- */

static void EnviarRespuesta(SOCKET s, const char *estado, const char *cuerpo)
{
    char cab[512];
    int largoCuerpo = (int)strlen(cuerpo);
    int n = snprintf(cab, sizeof(cab),
        "HTTP/1.1 %s\r\n"
        "Content-Type: application/json; charset=utf-8\r\n"
        "Content-Length: %d\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type, ngrok-skip-browser-warning\r\n"
        "Connection: close\r\n"
        "\r\n", estado, largoCuerpo);

    send(s, cab, n, 0);
    if (largoCuerpo > 0) send(s, cuerpo, largoCuerpo, 0);
}

static int LeerContentLength(const char *cabeceras, const char *fin)
{
    const char *p = cabeceras;
    while (p < fin && (p = strchr(p, '\n')) != NULL && p < fin) {
        p++;
        if (_strnicmp(p, "Content-Length:", 15) == 0) return atoi(p + 15);
    }
    return 0;
}

static DWORD WINAPI AtenderHTTP(LPVOID param)
{
    SOCKET s = *(SOCKET *)param;
    char peticion[TAM_PETICION];
    char metodo[8] = "", ruta[128] = "";
    char *finCab = NULL, *cuerpo, *q;
    int total = 0, contentLength = 0;
    DWORD limite = 5000;                            /* 5 s de espera maximo */

    free(param);
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&limite, sizeof(limite));

    while (total < TAM_PETICION - 1) {
        int n = recv(s, peticion + total, TAM_PETICION - 1 - total, 0);
        if (n <= 0) break;
        total += n;
        peticion[total] = '\0';

        if (!finCab) {
            finCab = strstr(peticion, "\r\n\r\n");
            if (finCab) contentLength = LeerContentLength(peticion, finCab);
        }
        if (finCab && total - (int)(finCab + 4 - peticion) >= contentLength) break;
    }

    if (!finCab) {
        EnviarRespuesta(s, "400 Bad Request", "{\"error\":\"peticion incompleta\"}");
    } else if (contentLength >= TAM_PETICION - 1) {
        EnviarRespuesta(s, "413 Payload Too Large", "{\"error\":\"cuerpo demasiado grande\"}");
    } else {
        cuerpo = finCab + 4;
        sscanf(peticion, "%7s %127s", metodo, ruta);
        q = strchr(ruta, '?');
        if (q) *q = '\0';                           /* ignora ?parametros */

        if (strcmp(metodo, "OPTIONS") == 0) {
            EnviarRespuesta(s, "200 OK", "");       /* preflight CORS */

        } else if (strcmp(metodo, "GET") == 0 && strcmp(ruta, "/mensajes") == 0) {
            char *json = ConstruirJsonHistorial();
            if (json) {
                EnviarRespuesta(s, "200 OK", json);
                free(json);
            } else {
                EnviarRespuesta(s, "500 Internal Server Error", "{\"error\":\"sin memoria\"}");
            }

        } else if (strcmp(metodo, "POST") == 0 && strcmp(ruta, "/enviar") == 0) {
            char usuario[TAM_NOMBRE] = "Web";
            char texto[TAM_TEXTO] = "";

            if (strchr(cuerpo, '{')) {              /* cuerpo JSON */
                ExtraerCampoJson(cuerpo, "usuario", usuario, sizeof(usuario));
                ExtraerCampoJson(cuerpo, "texto", texto, sizeof(texto));
            } else {                                /* cuerpo de texto plano */
                CopiarSeguro(texto, sizeof(texto), cuerpo);
            }
            LimpiarTexto(usuario);
            LimpiarTexto(texto);
            if (EsVacio(usuario)) CopiarSeguro(usuario, sizeof(usuario), "Web");

            if (EsVacio(texto)) {
                EnviarRespuesta(s, "400 Bad Request", "{\"error\":\"mensaje vacio\"}");
            } else {
                PublicarMensaje(usuario, texto, INVALID_SOCKET);
                EnviarRespuesta(s, "200 OK", "{\"ok\":true}");
            }

        } else {
            EnviarRespuesta(s, "404 Not Found", "{\"error\":\"ruta no encontrada\"}");
        }
    }

    shutdown(s, SD_SEND);
    closesocket(s);
    InterlockedDecrement(&httpActivos);
    return 0;
}

static DWORD WINAPI HiloServidorHTTP(LPVOID param)
{
    (void)param;
    for (;;) {
        SOCKET c = accept(sockHTTP, NULL, NULL);
        SOCKET *arg;
        HANDLE h;

        if (c == INVALID_SOCKET) {
            printf("[HTTP] accept fallo: %d\n", WSAGetLastError());
            Sleep(100);
            continue;
        }
        if (httpActivos >= MAX_HTTP_ACTIVOS) {
            const char *ocupado = "HTTP/1.1 503 Service Unavailable\r\nConnection: close\r\n\r\n";
            send(c, ocupado, (int)strlen(ocupado), 0);
            closesocket(c);
            continue;
        }

        arg = (SOCKET *)malloc(sizeof(SOCKET));
        if (!arg) { closesocket(c); continue; }
        *arg = c;

        InterlockedIncrement(&httpActivos);
        h = CreateThread(NULL, 0, AtenderHTTP, arg, 0, NULL);
        if (!h) {
            InterlockedDecrement(&httpActivos);
            free(arg);
            closesocket(c);
            continue;
        }
        CloseHandle(h);
    }
    return 0;
}

/* ---------------- Inicio del programa ---------------- */

static SOCKET CrearSocketEscucha(int puerto)
{
    struct sockaddr_in dir;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (s == INVALID_SOCKET) {
        printf("[ERROR] No se pudo crear el socket: %d\n", WSAGetLastError());
        return INVALID_SOCKET;
    }
    memset(&dir, 0, sizeof(dir));
    dir.sin_family = AF_INET;
    dir.sin_addr.s_addr = htonl(INADDR_ANY);
    dir.sin_port = htons((u_short)puerto);

    if (bind(s, (struct sockaddr *)&dir, sizeof(dir)) == SOCKET_ERROR) {
        printf("[ERROR] bind en el puerto %d fallo: %d (puerto ocupado?)\n", puerto, WSAGetLastError());
        closesocket(s);
        return INVALID_SOCKET;
    }
    if (listen(s, SOMAXCONN) == SOCKET_ERROR) {
        printf("[ERROR] listen en el puerto %d fallo: %d\n", puerto, WSAGetLastError());
        closesocket(s);
        return INVALID_SOCKET;
    }
    return s;
}

int main(void)
{
    WSADATA wsa;
    HANDLE hilos[2];

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("[ERROR] WSAStartup fallo: %d\n", WSAGetLastError());
        return 1;
    }
    InitializeCriticalSection(&mutexClientes);
    InitializeCriticalSection(&mutexHistorial);

    sockTCP  = CrearSocketEscucha(PUERTO_TCP);
    sockHTTP = CrearSocketEscucha(PUERTO_HTTP);
    if (sockTCP == INVALID_SOCKET || sockHTTP == INVALID_SOCKET) {
        if (sockTCP  != INVALID_SOCKET) closesocket(sockTCP);
        if (sockHTTP != INVALID_SOCKET) closesocket(sockHTTP);
        DeleteCriticalSection(&mutexClientes);
        DeleteCriticalSection(&mutexHistorial);
        WSACleanup();
        return 1;
    }

    printf("=== Servidor de la sala de chat ===\n");
    printf("[OK] Chat TCP  escuchando en el puerto %d (cliente.exe / nc)\n", PUERTO_TCP);
    printf("[OK] API HTTP  escuchando en el puerto %d (index.html)\n", PUERTO_HTTP);
    printf("Presiona Ctrl+C para detener el servidor.\n\n");

    hilos[0] = CreateThread(NULL, 0, HiloServidorTCP, NULL, 0, NULL);
    hilos[1] = CreateThread(NULL, 0, HiloServidorHTTP, NULL, 0, NULL);
    if (!hilos[0] || !hilos[1]) {
        printf("[ERROR] No se pudieron crear los hilos de escucha: %lu\n", GetLastError());
        return 1;
    }

    WaitForMultipleObjects(2, hilos, TRUE, INFINITE);

    CloseHandle(hilos[0]);
    CloseHandle(hilos[1]);
    closesocket(sockTCP);
    closesocket(sockHTTP);
    DeleteCriticalSection(&mutexClientes);
    DeleteCriticalSection(&mutexHistorial);
    WSACleanup();
    return 0;
}
