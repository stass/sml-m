// What the site's build takes of Node, without its types.

declare module "node:child_process";
declare module "node:fs";
declare module "node:path";
declare const process: { readonly argv: readonly string[]; readonly execPath: string; exitCode: number };
interface ImportMeta { readonly dirname: string }
