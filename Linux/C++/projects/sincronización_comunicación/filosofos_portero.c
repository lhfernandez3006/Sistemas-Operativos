/* Fig. 18 - Solución del "portero" o "camarero": limita a N-1 comensales
   compitiendo, evitando la espera circular total */
#include <stdio.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>                 // AGREGADO: para usleep()

#define RONDAS 5                    // AGREGADO: la guía usa while (1) (infinito)

sem_t tenedor[5];                   // inicializados en 1
sem_t comensales;                   // inicializado en 4 (N - 1)

// AGREGADO: la guía no define pensar() ni comer()
void pensar(void) { usleep(1000); }
void comer(int i) { printf("Filosofo %d come\n", i); usleep(1000); }

void *filosofo(void *num) {
    int i = *(int *)num;

    for (int r = 0; r < RONDAS; r++) {      // la guía: while (1)
        pensar();
        sem_wait(&comensales);              // como máximo 4 a la vez
        sem_wait(&tenedor[i]);
        usleep(10000);                      // AGREGADO: misma pausa que en las Figs. 16 y 17
        sem_wait(&tenedor[(i + 1) % 5]);
        comer(i);
        sem_post(&tenedor[i]);
        sem_post(&tenedor[(i + 1) % 5]);
        sem_post(&comensales);
    }
    return NULL;
}

// AGREGADO: la guía no incluye main()
int main() {
    pthread_t t[5];
    int id[5];

    for (int i = 0; i < 5; i++) sem_init(&tenedor[i], 0, 1);
    sem_init(&comensales, 0, 4);            // N - 1 = 4

    for (int i = 0; i < 5; i++) {
        id[i] = i;
        pthread_create(&t[i], NULL, filosofo, &id[i]);
    }
    for (int i = 0; i < 5; i++) pthread_join(t[i], NULL);

    printf("Todos terminaron sin bloqueo.\n");
    return 0;
}