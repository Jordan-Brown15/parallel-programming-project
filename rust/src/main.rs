mod color_map;

use std::{error::Error, fs,env, path::Path};

use color_map::map_inferno;
use image::{ImageBuffer, ImageReader, RgbImage, Rgba};

use crate::color_map::map_inferno_ansi;

const IMAGE_SIZE: usize = 128;
const DOMAIN_SIZE: f64 = 0.1; // m
const MAX_TEMPERATURE: f64 = 1600.0; // C
const TIME_STEP: f64 = 2.5e-4; // s
const DURATION: f64 = 15.0; // s (simulation time not realtime)

const PALETTE: [Rgba<u8>; 6] = [
    Rgba([166, 207, 215, 255]), // 0 Air
    Rgba([59, 96, 147, 255]),   // 1 Water
    Rgba([188, 121, 47, 255]),  // 2 Copper
    Rgba([156, 156, 156, 255]), // 3 Aluminum
    Rgba([50, 50, 50, 255]),    // 4 Steel
    Rgba([14, 14, 14, 255]),    // 5 Rubber
];

const MATERIAL_DIFFUSIVITY: [f64; 6] = [
    2.0e-5, // 0 Air
    1.4e-7, // 1 Water
    1.1e-4, // 2 Copper
    9.7e-5, // 3 Aluminum
    1.2e-5, // 4 Steel
    0.0,    // 5 Rubber
];

type Grid = Vec<Vec<f64>>;

fn main() -> Result<(), Box<dyn Error>> {
    let args: Vec<String> = env::args().collect();

    let mut experiment: u32 = 1;
    if let Some(arg1) = args.get(1) {
      experiment = arg1.parse()?;
    }

    let temperature = load_temperature(experiment)?;
    let diffusivity = load_diffusivity(experiment)?;

    simulate(temperature, &diffusivity, experiment);

    Ok(())
}

/// Loads the initial temperature grid from the red channel of an image. Mapping the value from the 0–255 to MAX_TEMPERATURE (C).
fn load_temperature(experiment: u32) -> Result<Grid, Box<dyn Error>> {
    let image = ImageReader::open(&format!("./experiment_{experiment}_heat.png"))?.decode()?.to_rgb8();
    Ok(image
        .rows()
        .map(|row| {
            row.map(|pixel| pixel[0] as f64 / 255.0 * MAX_TEMPERATURE)
                .collect()
        })
        .collect())
}

/// Loads the material grid from an image. Mapping color to material to diffusivity.
fn load_diffusivity(experiment: u32) -> Result<Grid, Box<dyn Error>> {
    let image = ImageReader::open(&format!("./experiment_{experiment}_color.png"))?.decode()?.to_rgba8();
    Ok(image
        .rows()
        .map(|row| row.map(diffusivity).collect())
        .collect())
}

/// Map Color to material to Diffusivity
fn diffusivity(pixel: &Rgba<u8>) -> f64 {
    let material = PALETTE
        .iter()
        .position(|color| color == pixel)
        .unwrap_or_else(|| { eprintln!("Invalid Material Color"); 0 });

    MATERIAL_DIFFUSIVITY[material]
}

/// Simulates many time steps the heat equation using the explicit finite-difference method.
fn simulate(mut temperature: Grid, diffusivity: &Grid, experiment: u32) -> Grid {
    let cell_size = DOMAIN_SIZE / IMAGE_SIZE as f64;
    let k = TIME_STEP / (cell_size * cell_size);
    let mut next = temperature.clone();
    let steps = (DURATION / TIME_STEP) as usize;

    for step in 0..steps {
        for y in 1..IMAGE_SIZE - 1 {
            for x in 1..IMAGE_SIZE - 1 {
                let center = temperature[y][x];
                let alpha = diffusivity[y][x];

                let flow = |neighbour: f64, neighbour_alpha: f64| {
                    alpha.min(neighbour_alpha) * (neighbour - center)
                };

                next[y][x] = center
                    + k * (flow(temperature[y - 1][x], diffusivity[y - 1][x])
                        + flow(temperature[y + 1][x], diffusivity[y + 1][x])
                        + flow(temperature[y][x - 1], diffusivity[y][x - 1])
                        + flow(temperature[y][x + 1], diffusivity[y][x + 1]));
            }
        }


        if step % 166 == 0 {
          print_temperture_map(&temperature, 2);
          save_temperature_map(&temperature, Path::new(&format!("./experiment_{experiment}_output/{step}.png"))).unwrap();
        }

        std::mem::swap(&mut temperature, &mut next);

    }

    temperature
}

fn save_temperature_map(temperature: &Grid, path: &Path) -> Result<(), Box<dyn Error>> {
    let mut image: RgbImage = ImageBuffer::new(IMAGE_SIZE as u32, IMAGE_SIZE as u32);

    if let Some(parent) = path.parent() {
      fs::create_dir_all(parent)?;
    }

    for (x, y, pixel) in image.enumerate_pixels_mut() {
        *pixel = map_inferno(temperature[y as usize][x as usize], 0.0, MAX_TEMPERATURE);
    }

    image.save(path)?;
    Ok(())
}

fn print_temperture_map(temperature: &Grid, scale: usize) {
  print!("\x1b[H");
  for row in temperature.iter().step_by(scale) {
    for cell in row.iter().step_by(scale) {
      print!("{}██", map_inferno_ansi(*cell, 0.0, MAX_TEMPERATURE))
    }
    println!("")
  }
}
