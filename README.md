# A Comparison of C & Rust Threads with a Thermal Diffusivity Solver

## Description

A 2D thermal diffusivity solver written twice, once in **C** using pthreads and once in **Rust** using std::thread. To facilitate the transfer of our existing knowledge of **C** threads to **Rust** threads. 
## Goals
- Write a thermal diffusivity solver to demonstrate and deepen our understanding of parallel programming concepts.
- Implement it in both C and Rust to give side by side code for comparison.
-
## The Solver

When a thermal system is out of equilibrium, it moves toward equilibrium according to the heat equation, which sets the rate of heat flow from the surrounding temperature:

```
∂T/∂t = α ∇²T
```

| Symbol | Meaning |
| ------ | ------- |
| `α`    | material diffusivity |
| `h`    | cell size |
| `dt`   | time step |

The temperature field is updated every time step using these constants.

## Results

![](./experiment-image.png)

| # | Name | Description |
| - | ---- | ----------- |
| 1 | Copper block | Heat diffusing through a single copper block |
| 2 | Multiple materials | Side-by-side columns of Air, H 2 O, Copper, Aluminum and Steel |
| 3 | Barrier | Copper plate with diagonal barriers blocking heat flow |
| 4 | Shape | Branching copper shape with a heat source at one end |
| 5 | Shape (maze) | Heat propagating through a maze-like copper shape |

Temperature is rendered with an inferno-style colour map (dark = cold, pale yellow = hot).

## C Vs Rust Threads

Both languages are compiled and use the same underlying OS thread API, so they perform similarly. Most concepts are shared; Rust adds more modern language features (and complexity).

| Concept      | C                                  | Rust                              |
| ------------ | ---------------------------------- | --------------------------------- |
| Spawn        | `pthread_create`                   | `thread::spawn`                   |
| Join         | `pthread_join(handle, NULL)`       | `handle.join()`                   |
| Arguments    | Passed as `void *`                 | Closure captures (`move`)         |
| Return value | Returned as `void *`               | Closure's return type `T`         |
| Mutex        | `pthread_mutex_t` *next to* the data | `Mutex<T>` *wrapping* the data  |

### Basic Thread
```c
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

// several args must be packed into a struct
typedef struct { int a, b; } AddArgs;

static void *add(void *p) {
    AddArgs *args = p;               // cast from void*
    int *out = malloc(sizeof *out);  // result must outlive the thread
    *out = args->a + args->b;
    return out;                      // returned as void*
}

int main(void) {
    AddArgs args = {2, 3};

    pthread_t tid;
    pthread_create(&tid, NULL, add, &args); // id passed as arg

    void *ret;
    pthread_join(tid, &ret); // id passed as arg
    int *sum = ret;
    printf("sum = %d\n", *sum);

    free(sum);
    return 0;
}
```
```rust
use std::thread;

fn main() {
    let (a, b) = (2, 3);

    // Thread handle returned directly
    // Args are captured by the closure
    let handle = thread::spawn(move || a + b);

    // Result returned directly
    let sum = handle.join().unwrap();
    println!("sum = {sum}");
}
```
### Mutex
```c
#include <pthread.h>
#include <stdio.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static long counter = 0;

static void *inc(void *arg) {
    (void)arg;
    for (int i = 0; i < 100000; i++) {
        pthread_mutex_lock(&lock);
        counter++;                   // critical section
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

int main(void) {
    pthread_t t[4];
    for (int i = 0; i < 4; i++) {
        pthread_create(&t[i], NULL, inc, NULL);
    }
    for (int i = 0; i < 4; i++) {
        pthread_join(t[i], NULL);
    }
    printf("%ld\n", counter);
    return 0;
}
```

```rust
use std::sync::{Arc, Mutex};
use std::thread;

fn main() {
    let counter = Arc::new(Mutex::new(0 u 64)); // mutex wrapping var

    let handles: Vec<_> = (0..4)
        .map(|_| {
            let counter = Arc::clone(&counter);
            thread::spawn(move || {
                for _ in 0..100_000 {
                    // lock() returns a Result and
                    // unlocks when the guard is dropped
                    *counter.lock().unwrap() += 1;
                }
            })
        })
        .collect();

    for h in handles {
        h.join().unwrap();
    }

    println!("{}", *counter.lock().unwrap());
}
```
## How to run

You must have a basic **C** and **Rust** tool chain installed

Rust:
```bash
cd rust
cargo run
```

C:
```bash
cd c
make run
```
## Contributions

Jordan Brown:
- Created parallel rust thread implementation
- Created presentation
- Created README

Daniel Bryon:
- Created parallel C thread implementation
