/* Fig. 13 - Productor-consumidor con buffer circular y 3 semáforos */
#include <stdio.h>
#include <pthread.h>
#include <semaphore.h>

#define N 10                                //Tamaño del buffer
int buffer[N];
int in = 0, out = 0;

sem_t mutex, vacios, llenos;

void *productor(void *arg) {
    int item;
    for (int i = 0; i < 50; i++) {
        item = i;                           //"Producir" un dato

        sem_wait(&vacios);                  //¿Hay espacio libre?
        sem_wait(&mutex);                   //Entrar a la SC del buffer

        buffer[in] = item;
        in = (in + 1) % N;

        sem_post(&mutex);                   //Salir de la SC del buffer
        sem_post(&llenos);                  //Hay un elemento más disponible
    }
    return NULL;
}

void *consumidor(void *arg) {
    int item;
    for (int i = 0; i < 50; i++) {
        sem_wait(&llenos);                  //¿Hay algo para consumir?
        sem_wait(&mutex);                   //Entrar a la SC del buffer

        item = buffer[out];
        out = (out + 1) % N;

        sem_post(&mutex);                  //Salir de la SC 
        sem_post(&vacios);                 //Hay un espacio libre más

        printf("Consumido: %d\n", item);
    }
    return NULL;
}

int main() {
    pthread_t prod, cons;
    sem_init(&mutex, 0, 1);
    sem_init(&vacios, 0, N);
    sem_init(&llenos, 0, 0);

    pthread_create(&prod, NULL, productor, NULL);
    pthread_create(&cons, NULL, consumidor, NULL);
    pthread_join(prod, NULL);
    pthread_join(cons, NULL);
    
    sem_destroy(&mutex); sem_destroy(&vacios); sem_destroy(&llenos);
    return 0;
}