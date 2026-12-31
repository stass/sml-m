// text: the one way by which a text that did not come from the page's own files
// reaches the document, as text and never as markup.

// What a screen shows as nothing or lets change the text around it: the controls, the
// marks that turn its direction, and the signs without a width.
const UNSEEN = /[\p{Cc}\p{Cf}\p{Co}\p{Cs}\p{Zl}\p{Zp}\p{Default_Ignorable_Code_Point}]/gu;

// Emoji of several signs that show as one picture, as a family does.
const PICTURE = /\p{Extended_Pictographic}[\ufe0f\p{Emoji_Modifier}]*(?:\u200d\p{Extended_Pictographic}[\ufe0f\p{Emoji_Modifier}]*)*/u;
const PICTURE_OR_UNSEEN = new RegExp(`(${PICTURE.source})|${UNSEEN.source}`, "gu");

// The signs in a text that do not show, and where each is.
export const unseenIn = (text: string): { readonly sign: string; readonly index: number }[] =>
  [...text.matchAll(PICTURE_OR_UNSEEN)].filter(([sign, picture]) => picture === undefined && sign !== "\n" && sign !== "\t")
    .map(({ 0: sign, index }) => ({ sign, index }));

// Whether the sign turns the direction of the text behind it.
export const isTurn = (sign: string): boolean => /[\u202a-\u202e\u2066-\u2069]/.test(sign);

export const named = (sign: string): string => `U+${sign.codePointAt(0)!.toString(16).toUpperCase().padStart(4, "0")}`;

const visible = (text: string): string => text.replace(UNSEEN, (sign) => `<${named(sign)}>`);

// Shows the lines in the element, in place of what was there.
export function show(element: { textContent: string | null }, ...lines: string[]): void {
  element.textContent = lines.map(visible).join("\n");
}

// Puts the nodes into the element, in place of what was there: one by one, since a browser
// takes only so many in one call, and a text can have more lines and signs than that.
export function fill(element: Element, nodes: Iterable<Node | string>): void {
  element.replaceChildren();
  for (const node of nodes) element.append(node);
}

// Shows a text with a bar at each sign that does not show.  The sign itself is in the
// bar, so that it takes the room that it takes in a field with the same text over it, and
// what it asks for ends there.
export function showBarred(element: Element, text: string): void {
  const nodes: (Node | string)[] = [];
  let from = 0;
  for (const { sign, index } of unseenIn(text)) {
    const bar = document.createElement("span");
    bar.className = "unseen";
    bar.textContent = sign;
    nodes.push(text.slice(from, index), bar);
    from = index + sign.length;
  }
  nodes.push(text.slice(from));
  fill(element, nodes);
}
