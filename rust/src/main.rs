use std::{thread::sleep, time::Duration};

use image::ImageBuffer;

const IMAGE_WIDTH: usize = 50;
const IMAGE_HEIGHT: usize = 50;

fn main() {

  let dt = 0.1;
  let h: f64 = 1.0;
  let a = 2.0;

  let a = [[1.0; IMAGE_WIDTH]; IMAGE_HEIGHT];
  let mut t = [[25.0; IMAGE_WIDTH]; IMAGE_HEIGHT];
  let mut prev_t;

  t[25][25] = 100000.0;

  for _ in 0..10000 {
    prev_t = t.clone();
    for y in 1..t.len()-1 {
      for x in 1..t[0].len()-1 {
          let r = a[y][x] * dt / h.powf(2.0);
          t[y][x] = prev_t[y][x] + r * (prev_t[y - 1][x] +
                                        prev_t[y][x - 1] +
                                        prev_t[y + 1][x] +
                                        prev_t[y][x + 1] - 4.0 * t[y][x]);
      }
    }
    print(t);
    sleep(Duration::from_secs_f64(dt));
  }
}

fn print(grid: [[f64; IMAGE_WIDTH]; IMAGE_HEIGHT]  ) {
  for y in 1..grid.len()-1 {
    for x in 1..grid[0].len()-1 {
      if grid[y][x] < 25.0 {
        print!("  ");
      } else if grid[y][x] < 50.0 {
        print!("\x1b[104m. ");
      } else if grid[y][x] < 75.0 {
        print!("\x1b[103m* ");
      } else {
        print!("\x1b[101m@ ");
      }
    }
    println!("");
  }
  println!("");
}
