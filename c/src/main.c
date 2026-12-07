#define _POSIX_C_SOURCE 200112L
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

#define WIDTH 128
#define HEIGHT 128
#define STEPS 2000
#define NUM_THREADS 4

// Visualization controls
#define STRIDE 3          // Print every Nth cell (128 / 3 ≈ 42 rows x 84 terminal columns)
#define RENDER_EVERY 10   // Render 1 frame every 10 simulation steps for smooth playback
#define MIN_TEMP 0.0
#define MAX_TEMP 1600.0

// Experiment 1 parameters: r = (1.1e-4 * 2.5e-4) / (0.00078125^2) = 0.045056
const double ALPHA = 1.1e-4;
const double H = 0.00078125;
const double DT = 2.5e-4;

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

// Maps temperature [0, 1600] to a 5-stop thermal RGB gradient:
// Blue (0) -> Cyan (400) -> Green (800) -> Yellow (1200) -> Red (1600)
void temp_to_rgb(double temp, int *red, int *green, int *blue) {
    double norm = (temp - MIN_TEMP) / (MAX_TEMP - MIN_TEMP);
    if (norm < 0.0) norm = 0.0;
    if (norm > 1.0) norm = 1.0;

    if (norm < 0.25) {
        double t = norm / 0.25;
        *red = 0;
        *green = (int)(255 * t);
        *blue = 255;
    } else if (norm < 0.5) {
        double t = (norm - 0.25) / 0.25;
        *red = 0;
        *green = 255;
        *blue = (int)(255 * (1.0 - t));
    } else if (norm < 0.75) {
        double t = (norm - 0.5) / 0.25;
        *red = (int)(255 * t);
        *green = 255;
        *blue = 0;
    } else {
        double t = (norm - 0.75) / 0.25;
        *red = 255;
        *green = (int)(255 * (1.0 - t));
        *blue = 0;
    }
}

void print_grid(const double* grid, int step) {
    // Move cursor to top-left corner for flicker-free in-place animation
    printf("\x1b[H");
    printf("Step: %d / %d | Center-Left (64,63): %.1f | Center-Right (64,64): %.1f\x1b[K\n",
           step, STEPS, grid[IDX(HEIGHT / 2, WIDTH / 2 - 1)], grid[IDX(HEIGHT / 2, WIDTH / 2)]);

    for (int y = 0; y < HEIGHT; y += STRIDE) {
        for (int x = 0; x < WIDTH; x += STRIDE) {
            int red, green, blue;
            temp_to_rgb(grid[IDX(y, x)], &red, &green, &blue);
            // Set 24-bit foreground color and print full block characters
            printf("\x1b[38;2;%d;%d;%dm██", red, green, blue);
        }
        printf("\x1b[0m\n");
    }
    fflush(stdout);
}

void* simulate_chunk(void* arg) {
    ThreadData* data = (ThreadData*)arg;
    struct timespec frame_delay = {0, 16000000L}; // ~60 FPS cap when rendering

    for (int step = 1; step <= STEPS; step++) {
        // 1. Compute next state for assigned interior rows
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

        // 3. Single thread swaps buffers and renders every Nth step
        if (rc == PTHREAD_BARRIER_SERIAL_THREAD) {
            double* temp = curr_grid;
            curr_grid = next_grid;
            next_grid = temp;

            if (step % RENDER_EVERY == 0 || step == STEPS) {
                print_grid(curr_grid, step);
                nanosleep(&frame_delay, NULL);
            }
        }

        // 4. Wait until buffer swap and render complete before next step
        pthread_barrier_wait(&barrier);
    }

    return NULL;
}

int main() {
    r = (ALPHA * DT) / (H * H);
    if (r > 0.25) {
        fprintf(stderr, "Warning: r = %f exceeds 0.25. Simulation may be unstable.\n", r);
    }

    curr_grid = malloc(WIDTH * HEIGHT * sizeof(double));
    next_grid = malloc(WIDTH * HEIGHT * sizeof(double));

    // Initialize left half (x < 64) to 0.0 and right half (x >= 64) to 1600.0
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            double initial_temp = (x < WIDTH / 2) ? 0.0 : 1600.0;
            curr_grid[IDX(y, x)] = initial_temp;
            next_grid[IDX(y, x)] = initial_temp;
        }
    }

    // Clear screen and hide cursor during animation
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

    printf("\x1b[0m\x1b[?25h\nSimulation complete.\n");

    pthread_barrier_destroy(&barrier);
    free(curr_grid);
    free(next_grid);

    return 0;
}