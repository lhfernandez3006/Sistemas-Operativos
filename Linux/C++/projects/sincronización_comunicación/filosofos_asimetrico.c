/* Fig. 17 - Solución por asimetría de orden: rompe la condición de espera circular */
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
    int primero, segundo;

    if (i % 2 == 0) {                   // filósofos pares: izquierdo primero
        primero = i;
        segundo = (i + 1) % 5;
    } else {                            // filósofos impares: derecho primero
        primero = (i + 1) % 5;
        segundo = i;
    }

    for (int r = 0; r < RONDAS; r++) {  // la guía: while (1)
        pensar();
        sem_wait(&tenedor[primero]);
        usleep(10000);                  // AGREGADO: misma pausa que en la Fig. 16, para comparar
        sem_wait(&tenedor[segundo]);
        comer(i);
        sem_post(&tenedor[primero]);
        sem_post(&tenedor[segundo]);
    }
    return NULL;
}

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