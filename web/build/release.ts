// release: where the site is, what it says of the release, and the addresses of the
// project's own repository that it leads to.  The last two follow from the version that the
// runtime has: one with -dev behind it is taken for the time before the first release.

// The site's own address, which is written down nowhere else in the site's sources.
export const ADDRESS = "https://sml-m.org/";
const REPOSITORY = "https://github.com/stass/sml-m";

export type Release = {
  // At the head of the page, and where it says how a board gets a program.
  readonly headline: string;
  readonly download: string;
  // The addresses of the source, and of a file or a directory in it, as this version has them.
  readonly source: string;
  readonly placeOf: (path: string, isDirectory: boolean) => string;
};

// Nothing for what is no version.
export function releaseOf(version: string): Release | undefined {
  if (!/^\d+(?:\.\d+)+(?:-dev)?$/.test(version)) return undefined;
  const isReleased = !version.endsWith("-dev");
  const state = isReleased ? `v${version}` : "master";
  const files = `${REPOSITORY}/releases/tag/v${version}`;
  return {
    source: `${REPOSITORY}/tree/${state}`,
    placeOf: (path, isDirectory) => `${REPOSITORY}/${isDirectory ? "tree" : "blob"}/${state}/${path}`,
    headline: isReleased ? `<a href="${files}">SML/M ${version}</a>` : "Nothing is released yet",
    download: isReleased
      ? `<a href="${files}">SML/M ${version}</a> is a download for the Mac, with <b>smlm</b> and the file for each board. Fetch it as <a href="docs/guide/1-first-blink.md">the guide's first page</a> says.`
      : `There is no download yet: today you <a href="docs/download.md#make-the-file-yourself">build <b>smlm</b> and the firmware from the source</a>.`,
  };
}

// The landing page without its links to the repository, and a page of the guide without
// those to any other site: a browser asks for nothing there until the visitor follows one.
// Nor does it ask for the address that a page names as its own.
const isWithin = (to: string): boolean => to.startsWith(`${REPOSITORY}/`) && !/\.\.|[^\w./:#-]/.test(to);
const withoutOwn = (page: string): string =>
  page.replace(/<link rel="canonical" href="([^"]*)">/, (link, to: string) => (to.startsWith(ADDRESS) ? "" : link));
export const withoutLinks = (page: string): string =>
  withoutOwn(page).replace(/<a href="([^"]*)">/g, (link, to: string) => (isWithin(to) ? "<a>" : link));
export const withoutGuideLinks = (page: string): string => withoutOwn(page).replace(/<a href="https:[^"]*">/g, "<a>");
