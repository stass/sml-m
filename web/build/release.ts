// release: what the page says of the release, and the addresses of the project's own
// repository that it leads to.  All of it follows from the version that the runtime has:
// one with -dev behind it is taken for the time before the first release.

const REPOSITORY = "https://github.com/stass/sml-m";

export type Release = {
  // At the head of the page, and where it says how a board gets a program.
  readonly headline: string;
  readonly download: string;
  // The addresses of the source and of its pages, as this version has them.
  readonly source: string;
  readonly docs: string;
};

// Nothing for what is no version.
export function releaseOf(version: string): Release | undefined {
  if (!/^\d+(?:\.\d+)+(?:-dev)?$/.test(version)) return undefined;
  const isReleased = !version.endsWith("-dev");
  const state = isReleased ? `v${version}` : "master";
  const files = `${REPOSITORY}/releases/tag/v${version}`;
  const docs = `${REPOSITORY}/blob/${state}/docs`;
  return {
    source: `${REPOSITORY}/tree/${state}`, docs,
    headline: isReleased ? `<a href="${files}">SML/M ${version}</a>` : "Nothing is released yet",
    download: isReleased
      ? `<a href="${files}">SML/M ${version}</a> is a download for the Mac, with <b>smlm</b> and the file for each board. Fetch it as <a href="${docs}/guide/1-first-blink.md">the guide's first page</a> says.`
      : `There is no download yet: today you <a href="${docs}/download.md#make-the-file-yourself">build <b>smlm</b> and the firmware from the source</a>.`,
  };
}

// A page without its links to the repository: a browser asks for nothing there until the
// visitor follows one.
const isWithin = (to: string): boolean => to.startsWith(`${REPOSITORY}/`) && !/\.\.|[^\w./:#-]/.test(to);
export const withoutLinks = (page: string): string =>
  page.replace(/<a href="([^"]*)">/g, (link, to: string) => (isWithin(to) ? "<a>" : link));

// The files of docs/ that a page leads to.
export const docsIn = (page: string, { docs }: Release): string[] =>
  [...page.matchAll(/<a href="([^"#]*)/g)].map(([, to]) => to!)
    .filter((to) => to.startsWith(`${docs}/`)).map((to) => `docs/${to.slice(docs.length + 1)}`);
