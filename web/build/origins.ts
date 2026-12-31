// origins: what a file of the site names of another site.  A browser would ask that
// site for it, so the site's build refuses the file.  It guards against a slip; whoever
// hides an address from it still meets the page's policy.

// Names of another site that ask for nothing: the name of SVG, which is no place.
const NO_PLACE = ["http://www.w3.org/2000/svg"];

// An address with its scheme, or one that takes the page's: // and then a host.  A
// comment has a space behind its two strokes.
const REST = "[^\\s\"'`<>)]*";
const ADDRESS = new RegExp(`\\b(?:https?|wss?|ftp):/${REST}|\\b[a-z][a-z0-9+.-]*://${REST}|(?<![:\\w/])//[^\\s"'\`<>)]${REST}`, "gi");

// The two strokes as they may be written in a script, in a style and in markup.
const plain = (text: string): string => text.replace(/\\\/|\\2f ?|&#(?:47|x2f);/gi, "/");

export const foreignIn = (text: string): string[] =>
  [...plain(text).matchAll(ADDRESS)].map(([address]) => address).filter((address) => !NO_PLACE.includes(address));
