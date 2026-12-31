// paint: the text of a program or of a project file as HTML, with its comments,
// strings and words marked for the page's style.

const WORDS = new Set((
  "and andalso case datatype else end fn fun if in let limit not of orelse region sig struct structure then val"
).split(" "));

const MARKUP: Readonly<Record<string, string>> = { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" };
export const escaped = (text: string): string => text.replace(/[&<>"]/g, (sign) => MARKUP[sign]!);

const marked = (tag: string, text: string): string => `<${tag}>${escaped(text)}</${tag}>`;

// A line in two parts: what it begins with, spaces or the sign of a comment, and the
// rest, which a narrow page can break and still keep to the right of the first.  What
// follows a break within code stands a little further in.
function hung(line: string): string {
  const [begins, tag = "", beginning] = /^(<i>)?((?:\(\* )? *)/.exec(line)!;
  const first = tag === "" ? beginning : `<i>${beginning}</i>`;
  const kind = tag === "" ? ' class="step"' : "";
  return `<span class="line"><span>${first}</span><span${kind}>${tag}${line.slice(begins.length)}\n</span></span>`;
}

export const painted = (program: string): string =>
  program.trimEnd().replace(/\(\*[^]*?\*\)|"(?:\\.|[^"\\\n])*"|[A-Za-z_][\w']*|[&<>"]/g, (text) => {
    if (text.startsWith("(*")) return text.split("\n").map((line) => marked("i", line)).join("\n");
    return WORDS.has(text) ? marked("b", text) : escaped(text);
  }).split("\n").map(hung).join("");

// A line of a project file that names a contact of the board carries it.
export const paintedProject = (project: string, contacts: ReadonlySet<string>): string =>
  project.trimEnd().split("\n").map((line) => {
    if (/^\[.*\]$/.test(line)) return marked("b", line);
    const contact = /^\w+ = (?:\{ at = )?"([^"]*)"/.exec(line)?.[1];
    if (contact === undefined || !contacts.has(contact)) return escaped(line);
    return `<span class="device" data-names="${escaped(contact)}">${escaped(line)}</span>`;
  }).join("\n");
