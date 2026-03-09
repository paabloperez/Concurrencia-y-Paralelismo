#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "op_count.h"
#include "options.h"

struct buffer {
    int *data;
    int size;
    pthread_mutex_t *locks; // Mutex por cada posición
};

struct thread_info {
    pthread_t thread_id;
    int thread_num;
};

struct args {
    int thread_num;
    int delay;
    int iterations;
    int print_wait;
    struct buffer *buffer;
};

// Mutex global para impresión evitando asi solapamientos
pthread_mutex_t print_mutex = PTHREAD_MUTEX_INITIALIZER;

// Mutex global para las iteraciones
pthread_mutex_t iterations_mutex = PTHREAD_MUTEX_INITIALIZER;
// Variable global para el número total de iteraciones
int iterations;

void *swap(void *ptr) {
    struct args *args = ptr;
    int i, j, tmp;

    while (1) {
        do {
            i = rand() % args -> buffer -> size;
            j = rand() % args -> buffer -> size;
        }while (i == j);

        pthread_mutex_lock(&iterations_mutex);
        if (iterations <= 0) {
            pthread_mutex_unlock(&iterations_mutex);
            break;
        }
        iterations--;
        pthread_mutex_unlock(&iterations_mutex);

        if (i > j) {
            int temp = i;
            i = j;
            j = temp;
        }

        pthread_mutex_lock(&args -> buffer -> locks[i]);
        pthread_mutex_lock(&args -> buffer -> locks[j]);

        pthread_mutex_lock(&print_mutex);
        printf("Thread %d swapping positions %d (== %d) and %d (== %d)\n",
               args->thread_num, i, args->buffer->data[i], j, args->buffer->data[j]);
        pthread_mutex_unlock(&print_mutex);

        tmp = args -> buffer -> data[i];
        if (args -> delay) usleep(args -> delay);

        args -> buffer -> data[i] = args -> buffer -> data[j];
        if (args -> delay) usleep(args -> delay);

        args -> buffer -> data[j] = tmp;
        if (args -> delay) usleep(args -> delay);

        inc_count();

        pthread_mutex_unlock(&args -> buffer -> locks[j]);
        pthread_mutex_unlock(&args -> buffer -> locks[i]);
    }
    return NULL;
}
/*
void *swap(void *ptr) {
    struct args *args = ptr;
    int local_iterations = 0;

    while (1) {
        pthread_mutex_lock(&iterations_mutex);
        if (iterations <= 0) {
            pthread_mutex_unlock(&iterations_mutex);
            break;
        }
        iterations--;
        pthread_mutex_unlock(&iterations_mutex);

        int i, j, tmp;

        i = rand() % args->buffer->size;
        j = rand() % args->buffer->size;

        if (i == j) continue; // Evitar intercambio en la misma posición

        if (i > j) { // Prevenir interbloqueos bloqueando siempre en el mismo orden
            int temp = i;
            i = j;
            j = temp;
        }

        pthread_mutex_lock(&args->buffer->locks[i]);
        pthread_mutex_lock(&args->buffer->locks[j]);

        pthread_mutex_lock(&print_mutex);
        printf("Thread %d swapping positions %d (== %d) and %d (== %d)\n",
            args->thread_num, i, args->buffer->data[i], j, args->buffer->data[j]);
        pthread_mutex_unlock(&print_mutex);

        tmp = args->buffer->data[i];
        if (args->delay) usleep(args->delay);

        args->buffer->data[i] = args->buffer->data[j];
        if (args->delay) usleep(args->delay);

        args->buffer->data[j] = tmp;
        if (args->delay) usleep(args->delay);

        inc_count();

        pthread_mutex_unlock(&args->buffer->locks[j]);
        pthread_mutex_unlock(&args->buffer->locks[i]);
    }
    return NULL;
}*/

void *print_thread(void *ptr) {
    struct args *args = ptr;
    printf("Starting print thread...\n");
    pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);

    while (1) {
        usleep(args->print_wait);

        pthread_mutex_lock(&print_mutex); // Bloquear impresión
        printf("Current buffer: ");
        for (int i = 0; i < args->buffer->size; i++) {
            printf("%d ", args->buffer->data[i]);
        }
        printf("\n");
        pthread_mutex_unlock(&print_mutex); // Desbloquear impresión
    }
    return NULL;
}

int cmp(int *e1, int *e2) {
    if (*e1 == *e2) return 0;
    if (*e1 < *e2) return -1;
    return 1;
}

void print_buffer(struct buffer buffer) {
    for (int i = 0; i < buffer.size; i++)
        printf("%i ", buffer.data[i]);
    printf("\n");
}

void start_threads(struct options opt) {
    int i;
    struct thread_info *threads;
    struct args *args;
    struct buffer buffer;
    pthread_t print_id;
    struct args print_args;

    srand(time(NULL));

    buffer.size = opt.buffer_size;
    buffer.data = malloc(opt.buffer_size * sizeof(int));
    buffer.locks = malloc(opt.buffer_size * sizeof(pthread_mutex_t));

    if (buffer.data == NULL || buffer.locks == NULL) {
        printf("Out of memory\n");
        free(buffer.data);
        free(buffer.locks);
        exit(1);
    }

    for (i = 0; i < buffer.size; i++) {
        pthread_mutex_init(&buffer.locks[i], NULL);
        buffer.data[i] = i;
    }

    printf("creating %d threads\n", opt.num_threads);
    threads = malloc(sizeof(struct thread_info) * opt.num_threads);
    args = malloc(sizeof(struct args) * opt.num_threads);

    if (threads == NULL || args == NULL) {
        printf("Not enough memory\n");
        free(buffer.data);
        free(buffer.locks);
        free(threads);
        free(args);
        exit(1);
    }

    printf("Buffer before: ");
    print_buffer(buffer);

    print_args.buffer = &buffer;
    print_args.print_wait = opt.print_wait;
    print_args.thread_num = 0;
    print_args.iterations = 0;
    print_args.delay = 0;

    if (pthread_create(&print_id, NULL, print_thread, &print_args) != 0) {
        printf("Could not create print thread\n");
        exit(1);
    }

    iterations = opt.iterations;

    for (i = 0; i < opt.num_threads; i++) {
        threads[i].thread_num = i;

        args[i].thread_num = i;
        args[i].buffer = &buffer;
        args[i].delay = opt.delay;
        args[i].print_wait = opt.print_wait;

        if (pthread_create(&threads[i].thread_id, NULL, swap, &args[i]) != 0) {
            printf("Could not create thread #%d\n", i);
            exit(1);
        }
    }

    for (i = 0; i < opt.num_threads; i++)
        pthread_join(threads[i].thread_id, NULL);

    pthread_cancel(print_id);
    pthread_join(print_id, NULL);

    printf("Buffer after:  ");
    qsort(buffer.data, opt.buffer_size, sizeof(int), (int (*)(const void *, const void *)) cmp);
    print_buffer(buffer);

    printf("iterations: %d\n", get_count());

    for (i = 0; i < buffer.size; i++)
        pthread_mutex_destroy(&buffer.locks[i]);

    free(args);
    free(threads);
    free(buffer.data);
    free(buffer.locks);

    pthread_exit(NULL);
}

int main(int argc, char **argv) {
    struct options opt;

    opt.num_threads = 10;
    opt.buffer_size = 10;
    opt.iterations = 100;
    opt.delay = 10;
    opt.print_wait = 100000;

    read_options(argc, argv, &opt);
    start_threads(opt);

    exit(0);
}
