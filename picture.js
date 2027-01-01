// picture: what the picture of any board is to the page, and what the pictures of the
// boards have in common.
export function layOver(element, [left, top, width, height], [allLeft, allTop, allWidth, allHeight]) {
    element.style.left = `${(100 * (left - allLeft)) / allWidth}%`;
    element.style.top = `${(100 * (top - allTop)) / allHeight}%`;
    element.style.width = `${(100 * width) / allWidth}%`;
    element.style.height = `${(100 * height) / allHeight}%`;
}
// The share of a screen's light that a share of the LED's light needs.
export const encoded = (light) => (light <= 0.0031308 ? 12.92 * light : 1.055 * light ** (1 / 2.4) - 0.055);
// The color of an LED on a page.  Its hue is the one that was sent.  An eye finds an LED
// at a sixth of its light nearly as bright as at all of it, and a page would show that
// one black, so the brightness here goes by the sixth root.
export function colorOf([red, green, blue]) {
    const most = Math.max(red, green, blue);
    if (most === 0)
        return "#000";
    const bright = 255 * (most / 255) ** (1 / 6);
    return `rgb(${[red, green, blue].map((each) => Math.round(bright * encoded(each / most))).join(" ")})`;
}
