#define _POSIX_C_SOURCE 200112L
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

#define WIDTH 50
#define HEIGHT 50
#define STEPS 1000
#define NUM_THREADS 4

// Matching Rust parameters: r = (1.0 * 0.1) / (1.0 * 1.0) = 0.1
const double ALPHA = 1.0;
const double H = 1.0;
const double DT = 0.1;

double *curr_grid;
double *next_grid;
double r;
pthread_barrier_t barrier;

typedef struct {
    int thread_id;
    int start_row;
    int end_row;
} ThreadData;

#define IDX(row, col) ((row) * WIDTH + (col))

void print_grid(const double* grid, int step) {
    // Move cursor to top-left so frames animate in place without scrolling
    printf("\x1b[H");
    printf("Step: %d / %d | Center Temp: %.2f\x1b[K\n", step, STEPS, grid[IDX(HEIGHT / 2, WIDTH / 2)]);

    for (int y = 1; y < HEIGHT - 1; y++) {
        for (int x = 1; x < WIDTH - 1; x++) {
            double val = grid[IDX(y, x)];
            if (val <= 25.0001) {
                printf("\x1b[0m  ");
            } else if (val < 50.0) {
                printf("\x1b[104m. "); // Blue background
            } else if (val < 75.0) {
                printf("\x1b[103m* "); // Yellow background
            } else {
                printf("\x1b[101m@ "); // Red background
            }
        }
        printf("\x1b[0m\n"); // Reset color at end of each row
    }
    fflush(stdout);
}

void* simulate_chunk(void* arg) {
    ThreadData* data = (ThreadData*)arg;
    struct timespec delay = {0, (long)(DT * 1e9)}; // Sleep DT seconds per frame

    for (int step = 1; step <= STEPS; step++) {
        // 1. Compute next state for assigned rows
        for (int i = data->start_row; i < data->end_row; i++) {
            for (int j = 1; j < WIDTH - 1; j++) {
                double t_center = curr_grid[IDX(i, j)];
                double t_up     = curr_grid[IDX(i - 1, j)];
                double t_down   = curr_grid[IDX(i + 1, j)];
                double t_left   = curr_grid[IDX(i, j - 1)];
                double t_right  = curr_grid[IDX(i, j + 1)];

                next_grid[IDX(i, j)] = t_center + r * ((t_up + t_down + t_left + t_right) - 4.0 * t_center);
            }
        }

        // 2. Wait for all threads to finish computing this step
        int rc = pthread_barrier_wait(&barrier);

        // 3. One thread swaps buffers, renders the frame, and paces the animation
        if (rc == PTHREAD_BARRIER_SERIAL_THREAD) {
            double* temp = curr_grid;
            curr_grid = next_grid;
            next_grid = temp;

            print_grid(curr_grid, step);
            nanosleep(&delay, NULL);
        }

        // 4. Wait until swap and render finish before starting the next step
        pthread_barrier_wait(&barrier);
    }

    return NULL;
}

int main() {
    r = (ALPHA * DT) / (H * H);

    curr_grid = malloc(WIDTH * HEIGHT * sizeof(double));
    next_grid = malloc(WIDTH * HEIGHT * sizeof(double));

    // Initialize entire grid and boundaries to 25.0
    for (int i = 0; i < WIDTH * HEIGHT; i++) {
        curr_grid[i] = 25.0;
        next_grid[i] = 25.0;
    }

    // Set center heat spike to 100,000.0
    curr_grid[IDX(HEIGHT / 2, WIDTH / 2)] = 100000.0;
    next_grid[IDX(HEIGHT / 2, WIDTH / 2)] = 100000.0;

    // Clear terminal and hide cursor during animation
    printf("\x1b[2J\x1b[H\x1b[?25l");

    pthread_t threads[NUM_THREADS];
    ThreadData thread_data[NUM_THREADS];
    pthread_barrier_init(&barrier, NULL, NUM_THREADS);

    int interior_rows = HEIGHT - 2;
    int rows_per_thread = interior_rows / NUM_THREADS;
    int remainder = interior_rows % NUM_THREADS;
    int current_row = 1;

    for (int t = 0; t < NUM_THREADS; t++) {
        thread_data[t].thread_id = t;
        thread_data[t].start_row = current_row;
        int extra = (t < remainder) ? 1 : 0;
        thread_data[t].end_row = current_row + rows_per_thread + extra;
        current_row = thread_data[t].end_row;

        pthread_create(&threads[t], NULL, simulate_chunk, &thread_data[t]);
    }

    for (int t = 0; t < NUM_THREADS; t++) {
        pthread_join(threads[t], NULL);
    }

    // Restore cursor and terminal colors
    printf("\x1b[0m\x1b[?25h\nSimulation complete.\n");

    pthread_barrier_destroy(&barrier);
    free(curr_grid);
    free(next_grid);

    return 0;
}