// held: the presses of a visitor who is faster than the page.  This script comes before the
// first control, and a press on a control waits here until the page is open.  One on Run is
// never kept: the page begins by itself, and a program that came in a link is to be read
// first.  Where the page's code does not come, this says so.  No module, so its names are
// the page's own.

const DOES_NOT_RUN = "The board does not run here. Loading the page again may help; an old browser cannot run it.";

const heldPresses: HTMLButtonElement[] = [];

function holdPress(event: MouseEvent): void {
  const control = (event.target as Element).closest<HTMLButtonElement>("button:not(#go)");
  if (control === null) return;
  event.stopPropagation();
  heldPresses.push(control);
}
// A script that did not come, or one that failed: both after the page's text is there.
function sayNotCome({ target }: Event): void {
  if (target !== window && !(target instanceof HTMLScriptElement)) return;
  // A page that shows its console only with its code has a place of its own for this.
  const absent = document.getElementById("absent");
  if (absent !== null) absent.hidden = false;
  (absent ?? document.getElementById("out")!).textContent = DOES_NOT_RUN;
}
document.addEventListener("click", holdPress, true);
addEventListener("error", sayNotCome, true);

// Makes each of them, in their order, now that the page hears them.
function makeHeldPresses(): void {
  document.removeEventListener("click", holdPress, true);
  removeEventListener("error", sayNotCome, true);
  for (const control of heldPresses) control.click();
}
