// picture: the drawn board in the page.  The picture has a wire to its light from each
// contact, and of those it shows the one that the program's light is on.

import type { Placed } from "./page_tables.ts";

// The contact of the board's own light, which has no wire.
const OWN = "LED";

const all = (root: ParentNode, chosen: string): Element[] => [...root.querySelectorAll(chosen)];

export type Picture = {
  // The bench of a program that has started.
  place(bench: readonly Placed[]): void;
  // How bright the light of the device at this place of the bench is, from 0 to 1.
  lighten(device: number, brightness: number): void;
  darken(): void;
  // The contact in the picture's words, its pin among them.
  described(contact: string): string;
};

export function madePicture(root: Element): Picture {
  const light = root.querySelector("#light")!;
  const own = root.querySelector(`[data-contact="${OWN}"]`)!;
  let placed: Element[] = [];

  function glow(drawn: Element, brightness: number): void {
    for (const part of all(drawn, ".glow")) part.setAttribute("opacity", String(brightness));
  }

  return {
    place(bench) {
      placed = bench.map(({ contacts: [contact] }) => (contact === OWN ? own : light));
      const [wired] = bench.flatMap((device) => device.contacts).filter((name) => name !== OWN);
      for (const wire of all(light, "[data-wire]")) {
        wire.classList.toggle("unused", wire.getAttribute("data-wire") !== wired);
      }
    },
    lighten(device, brightness) {
      const drawn = placed[device];
      if (drawn !== undefined) glow(drawn, brightness);
    },
    darken() {
      for (const drawn of [light, own]) glow(drawn, 0);
    },
    described(contact) {
      const drawn = all(root, "[data-contact]").find((each) => each.getAttribute("data-contact") === contact);
      return drawn?.getAttribute("data-says") ?? contact;
    },
  };
}
