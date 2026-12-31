// What the site's build takes of Node, without its types.

declare module "node:child_process";
declare module "node:fs";
declare module "node:path";
declare const Buffer: { from(text: string, form?: "base64"): Uint8Array & { equals(other: Uint8Array): boolean } };
declare const process: { readonly argv: readonly string[]; readonly execPath: string; exitCode: number };
interface ImportMeta { readonly dirname: string }
