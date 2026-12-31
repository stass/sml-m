// tune: the tune of a program as bars, where a note's height is its pitch and its
// width its length.  Each bar carries the note, for the page to play.

const WIDTH = 377;
const HEIGHT = 250;
const BETWEEN = 4;
// The pitches, in hertz, of the lowest bar and of one as high as the figure.
const LOWEST = 196;
const HIGHEST = 330;
const LOWEST_BAR = 60;

export function tuneFigure(program: string): string {
  const notes = [...program.matchAll(/\((\d+), (\d+)\)/g)].map(([, hertz, length]) => [Number(hertz), Number(length)] as const);
  const whole = notes.reduce((sum, [, length]) => sum + length, 0);
  let left = 0;
  return notes.map(([hertz, length]) => {
    const width = (length / whole) * WIDTH;
    const height = hertz === 0 ? 0 : LOWEST_BAR + ((hertz - LOWEST) / (HIGHEST - LOWEST)) * (HEIGHT - LOWEST_BAR);
    const bar = `<rect data-hertz="${hertz}" data-milliseconds="${length}" x="${(left + BETWEEN / 2).toFixed(2)}" ` +
      `y="${(HEIGHT - height).toFixed(2)}" width="${(width - BETWEEN).toFixed(2)}" height="${height.toFixed(2)}"/>`;
    left += width;
    return bar;
  }).join("");
}
