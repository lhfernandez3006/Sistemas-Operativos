/* Fig. 9 - Exclusión mutua con sem_t */
#include <stdio.h>
#include <pthread.h>
#include <semaphore.h>

sem_t mutex_sem;
int contador = 0;

void *incrementar(void *arg) {
    for (int i = 0; i < 100000; i++) {
        sem_wait(&mutex_sem);               //P(S): Entrar a la sección crítica
        contador++;
        sem_post(&mutex_sem);               //V(S): Salir de la sección crítica 
    }
    return NULL;
}

int main() {
    pthread_t t1, t2;
    sem_init(&mutex_sem, 0, 1);             //Binario, inicia "libre"

    pthread_create(&t1, NULL, incrementar, NULL);
    pthread_create(&t2, NULL, incrementar, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    
    printf("Contador final: %d\n", contador);  //Siempre debe ser 200000
    sem_destroy(&mutex_sem);
    return 0;
}