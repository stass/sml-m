// shapes: the pieces of a drawing in the units of its picture, as the text of an SVG.

export const box = (name: string, left: number, top: number, width: number, height: number): string =>
  `<rect class="${name}" x="${left}" y="${top}" width="${width}" height="${height}"/>`;
export const dot = (name: string, left: number, top: number, radius: number): string =>
  `<circle class="${name}" cx="${left}" cy="${top}" r="${radius}"/>`;
export const words = (name: string, left: number, top: number, text: string, size: number): string =>
  `<text class="${name}" x="${left}" y="${top}" font-size="${size}">${text}</text>`;
export const times = (count: number, drawn: (index: number) => string): string =>
  Array.from({ length: count }, (_, i) => drawn(i)).join("");
