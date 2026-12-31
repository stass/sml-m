// text: the one way by which a text that did not come from the page's own files
// reaches the document, as text and never as markup.

// What a screen shows as nothing or lets change the text around it: the controls, the
// marks that turn its direction, and the signs without a width.
const UNSEEN = /[\p{Cc}\p{Cf}\p{Co}\p{Cs}\p{Zl}\p{Zp}\p{Default_Ignorable_Code_Point}]/gu;

const visible = (text: string): string =>
  text.replace(UNSEEN, (sign) => `<U+${sign.codePointAt(0)!.toString(16).toUpperCase().padStart(4, "0")}>`);

// Shows the lines in the element, in place of what was there.
export function show(element: { textContent: string | null }, ...lines: string[]): void {
  element.textContent = lines.map(visible).join("\n");
}
