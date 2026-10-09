/* Fig. 16 - Solución ingenua: puede producir bloqueo mutuo (espera circular) */
#include <stdio.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>                 // AGREGADO: para usleep()

#define RONDAS 5                    // AGREGADO: la guía usa while (1) (infinito)

sem_t tenedor[5];                   // 5 semáforos binarios, inicializados en 1

// AGREGADO: la guía no define pensar() ni comer()
void pensar(void) { usleep(1000); }
void comer(int i) { printf("Filosofo %d come\n", i); usleep(1000); }

void *filosofo(void *num) {
    int i = *(int *)num;

    for (int r = 0; r < RONDAS; r++) {      // la guía: while (1)
        pensar();
        sem_wait(&tenedor[i]);              // tenedor izquierdo
        usleep(10000);                      // AGREGADO: pausa para provocar el deadlock
        sem_wait(&tenedor[(i + 1) % 5]);    // tenedor derecho
        comer(i);
        sem_post(&tenedor[i]);
        sem_post(&tenedor[(i + 1) % 5]);
    }
    return NULL;
}

// ¡PELIGRO! Si los 5 filósofos ejecutan el primer sem_wait()
// casi simultáneamente, los 5 quedan bloqueados para siempre.

// AGREGADO: la guía no incluye main()
int main() {
    pthread_t t[5];
    int id[5];

    for (int i = 0; i < 5; i++) sem_init(&tenedor[i], 0, 1);

    for (int i = 0; i < 5; i++) {
        id[i] = i;
        pthread_create(&t[i], NULL, filosofo, &id[i]);
    }
    for (int i = 0; i < 5; i++) pthread_join(t[i], NULL);

    printf("Todos terminaron sin bloqueo.\n");
    return 0;
}