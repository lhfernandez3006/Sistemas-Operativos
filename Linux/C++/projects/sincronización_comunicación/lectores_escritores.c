/* Fig. 14 - Solución clásica de lectores-escritores con prioridad a los lectores */
#include <stdio.h>
#include <pthread.h>
#include <semaphore.h>

sem_t mutex_lectores;   // protege la variable contador_lectores
sem_t recurso_db;       // exclusión mutua sobre el recurso compartido
int contador_lectores = 0;

void *lector(void *arg) {
    sem_wait(&mutex_lectores);
    contador_lectores++;
    if (contador_lectores == 1)
        sem_wait(&recurso_db);      // el primer lector bloquea a los escritores
    sem_post(&mutex_lectores);

    // ---- leer la base de datos ----
    printf("Lector leyendo...\n");

    sem_wait(&mutex_lectores);
    contador_lectores--;
    if (contador_lectores == 0)
        sem_post(&recurso_db);      // el último lector libera a los escritores
    sem_post(&mutex_lectores);
    return NULL;
}

void *escritor(void *arg) {
    sem_wait(&recurso_db);          // acceso exclusivo: ni lectores ni escritores
    printf("Escritor escribiendo...\n");
    // ---- escribir en la base de datos ----
    sem_post(&recurso_db);
    return NULL;
}

int main() {
    sem_init(&mutex_lectores, 0, 1);
    sem_init(&recurso_db, 0, 1);

    // ... crear hilos lector()/escritor() con pthread_create ...
    // (AGREGADO: la guía deja esto sin escribir; sin estas líneas el programa no hace nada)
    pthread_t lect[5], escr[2];
    for (int i = 0; i < 5; i++) pthread_create(&lect[i], NULL, lector, NULL);
    for (int i = 0; i < 2; i++) pthread_create(&escr[i], NULL, escritor, NULL);
    for (int i = 0; i < 5; i++) pthread_join(lect[i], NULL);
    for (int i = 0; i < 2; i++) pthread_join(escr[i], NULL);

    sem_destroy(&mutex_lectores);
    sem_destroy(&recurso_db);
    return 0;
}