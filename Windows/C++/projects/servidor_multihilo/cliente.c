/*
 * cliente.c - Cliente de consola para la sala de chat (TCP) en Windows
 * Sistemas Operativos - UNINTEP
 *
 * Uso:   cliente.exe [host] [puerto]
 * Ej.:   cliente.exe                      -> 100.102.53.124:7071
 *        cliente.exe 192.168.1.20 7070
 *        cliente.exe mi-sala.duckdns.org 7070
 *
 * Escribe "/salir" para desconectarte.
 * Compilar (MinGW): gcc cliente.c -o cliente.exe -lws2_32
 */
#define _WIN32_WINNT 0x0601
#define _CRT_SECURE_NO_WARNINGS

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "ws2_32.lib") /* MSVC; en GCC usar -lws2_32 */

#define HOST_POR_DEFECTO    "100.102.53.124"
#define PUERTO_POR_DEFECTO  "7071"
#define TAM_BUFFER          1024
#define TAM_ENTRADA         512

static SOCKET sock = INVALID_SOCKET;
static volatile LONG saliendo = 0;      /* 1 cuando el usuario escribe /salir */

/* Hilo que imprime todo lo que llega del servidor. */
static DWORD WINAPI HiloRecepcion(LPVOID param)
{
    char buffer[TAM_BUFFER];
    int n;
    (void)param;

    while ((n = recv(sock, buffer, TAM_BUFFER - 1, 0)) > 0) {
        buffer[n] = '\0';
        printf("%s", buffer);
        fflush(stdout);
    }

    if (!saliendo) {
        printf("\n[CLIENTE] El servidor cerro la conexion.\n");
        fflush(stdout);
        closesocket(sock);
        WSACleanup();
        exit(0);
    }
    return 0;
}

/* Resuelve el host (IP o nombre de dominio) y se conecta. */
static SOCKET ConectarAlServidor(const char *host, const char *puerto)
{
    struct addrinfo pistas, *resultados = NULL, *p;
    SOCKET s = INVALID_SOCKET;

    memset(&pistas, 0, sizeof(pistas));
    pistas.ai_family = AF_INET;
    pistas.ai_socktype = SOCK_STREAM;
    pistas.ai_protocol = IPPROTO_TCP;

    if (getaddrinfo(host, puerto, &pistas, &resultados) != 0) {
        printf("[ERROR] No se pudo resolver '%s' (codigo %d)\n", host, WSAGetLastError());
        return INVALID_SOCKET;
    }

    for (p = resultados; p != NULL; p = p->ai_next) {
        s = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (s == INVALID_SOCKET) continue;
        if (connect(s, p->ai_addr, (int)p->ai_addrlen) == 0) break;
        closesocket(s);
        s = INVALID_SOCKET;
    }
    freeaddrinfo(resultados);
    return s;
}

int main(int argc, char *argv[])
{
    const char *host = (argc > 1) ? argv[1] : HOST_POR_DEFECTO;
    const char *puerto = (argc > 2) ? argv[2] : PUERTO_POR_DEFECTO;
    WSADATA wsa;
    HANDLE hiloRecepcion;
    char entrada[TAM_ENTRADA];

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("[ERROR] WSAStartup fallo: %d\n", WSAGetLastError());
        return 1;
    }

    printf("[CLIENTE] Conectando a %s:%s ...\n", host, puerto);
    sock = ConectarAlServidor(host, puerto);
    if (sock == INVALID_SOCKET) {
        printf("[ERROR] No se pudo conectar. Verifica que servidor.exe este en ejecucion.\n");
        WSACleanup();
        return 1;
    }
    printf("[CLIENTE] Conectado. Escribe /salir para terminar.\n\n");

    hiloRecepcion = CreateThread(NULL, 0, HiloRecepcion, NULL, 0, NULL);
    if (!hiloRecepcion) {
        printf("[ERROR] No se pudo crear el hilo de recepcion: %lu\n", GetLastError());
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    /* Hilo principal: lee el teclado y envia cada linea al servidor. */
    while (fgets(entrada, sizeof(entrada), stdin) != NULL) {
        size_t largo = strlen(entrada);

        if (strncmp(entrada, "/salir", 6) == 0) break;
        if (largo > 0 && entrada[largo - 1] != '\n' && largo < sizeof(entrada) - 1) {
            entrada[largo++] = '\n';            /* asegura el fin de linea */
            entrada[largo] = '\0';
        }
        if (send(sock, entrada, (int)largo, 0) == SOCKET_ERROR) {
            printf("[ERROR] Fallo el envio: %d\n", WSAGetLastError());
            break;
        }
    }

    InterlockedExchange(&saliendo, 1);
    shutdown(sock, SD_BOTH);
    closesocket(sock);
    WaitForSingleObject(hiloRecepcion, 1000);
    CloseHandle(hiloRecepcion);
    WSACleanup();
    printf("[CLIENTE] Desconectado.\n");
    return 0;
}
