// letters: the shapes of the name, for the head of each page.

const symbols = `
  <symbol id="s" viewBox="0 0 160 250"><path d="M0 0H160L140.6 54H62V98H160V250H0L19.4 196H98V152H0Z"/></symbol>
  <symbol id="l" viewBox="0 0 150 250"><path d="M0 0H62V196H150L130.6 250H0Z"/></symbol>
  <symbol id="slash" viewBox="0 0 152 250"><path d="M0 250L90 0H152L62 250Z"/></symbol>
  <symbol id="m" viewBox="0 0 242 250"><path d="M43 0H242V250H180V54H152V250H90V54H62V250H0V119Z"/></symbol>
  <symbol id="mark" viewBox="0 0 377 250"><use href="#slash" width="152" height="250"/><use href="#m" x="135" width="242" height="250"/></symbol>`;

export const letters = symbols.trim();

// The name, as a picture with the name for who does not see it.
export const wordmark =
  '<svg class="wordmark" viewBox="0 0 976 250" role="img" aria-label="SML/M">' +
  '<use href="#s" width="160" height="250"/><use href="#m" x="180" width="242" height="250"/>' +
  '<use href="#l" x="442" width="150" height="250"/><use class="red" href="#mark" x="599" width="377" height="250"/></svg>';
