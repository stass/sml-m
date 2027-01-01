// led_wall: a panel of color LEDs on a canvas of the page.  Each LED is a round lens on
// black, all of one size whatever the width of the page, and what changes with a picture
// is the light behind them.

import { constants } from "./page_tables.ts";
import { encoded } from "./picture.ts";

const { panelColumns: COLUMNS, panelRows: ROWS } = constants;

// A lens with no light in it is seen all the same.
const UNLIT = [36, 31, 23] as const;
// Dots of the canvas from one LED to the next, the radius of a lens, and what is between them.
export const PITCH = 16;
export const LENS = 6.6;
export const BETWEEN = "#14110C";

// The share of the screen's light for each share of an LED's.
const SHOWN = Uint8Array.from({ length: 256 }, (_, light) => Math.round(255 * encoded(light / 255)));

// The dots of a picture, one for each LED: red, green, blue and no transparence.
export function lightsOf(colors: Uint8Array): Uint8ClampedArray<ArrayBuffer> {
  const lights = new Uint8ClampedArray(4 * COLUMNS * ROWS).fill(255);
  for (let led = 0; led < COLUMNS * ROWS; led++) {
    UNLIT.forEach((least, part) => { lights[4 * led + part] = Math.max(least, SHOWN[colors[3 * led + part]!]!); });
  }
  return lights;
}

function sheet(width: number, height: number): readonly [HTMLCanvasElement, CanvasRenderingContext2D] {
  const canvas = document.createElement("canvas");
  canvas.width = width;
  canvas.height = height;
  return [canvas, canvas.getContext("2d")!];
}

const DARK = new Uint8Array(3 * COLUMNS * ROWS);

// What shows the colors of the LEDs on the canvas, or a dark panel, as it is at first.
// In a browser that has no canvas to draw on it shows nothing, and the page goes on.
export function madeWall(canvas: HTMLCanvasElement): (colors: Uint8Array | undefined) => void {
  const [width, height] = [COLUMNS * PITCH, ROWS * PITCH];
  canvas.width = width;
  canvas.height = height;
  const ink = canvas.getContext("2d", { alpha: false });
  if (ink === null) return () => {};
  const [picture, lights] = sheet(COLUMNS, ROWS);
  const [front, holes] = sheet(width, height);
  holes.fillStyle = BETWEEN;
  holes.fillRect(0, 0, width, height);
  holes.globalCompositeOperation = "destination-out";
  for (let led = 0; led < COLUMNS * ROWS; led++) {
    holes.beginPath();
    holes.arc((led % COLUMNS + 0.5) * PITCH, (Math.floor(led / COLUMNS) + 0.5) * PITCH, LENS, 0, 2 * Math.PI);
    holes.fill();
  }
  const light = (colors: Uint8Array = DARK): void => {
    lights.putImageData(new ImageData(lightsOf(colors), COLUMNS, ROWS), 0, 0);
    ink.imageSmoothingEnabled = false;
    ink.drawImage(picture, 0, 0, width, height);
    ink.drawImage(front, 0, 0);
  };
  light();
  return light;
}
