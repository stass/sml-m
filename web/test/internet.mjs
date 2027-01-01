// SPDX-License-Identifier: BSD-2-Clause
//
// All that a browser under test can reach by HTTP, but for what a Mac's WebKit asks of this very
// machine, which it asks past any proxy: the site as a host of static files gives it,
// and for every other address an entry in the list and no answer.

import { readFileSync } from "node:fs";
import { createServer } from "node:http";
import { extname, join } from "node:path";

const KINDS = {
  ".css": "text/css", ".html": "text/html", ".js": "text/javascript", ".svg": "image/svg+xml", ".txt": "text/plain",
  ".wasm": "application/wasm", ".woff2": "font/woff2",
};
// The site's address, for a browser that has this server as its proxy: below a path, as a
// host of many sites has it, so a file that is asked for at the host's own root is no file
// of the site.
export const PAGE = "http://page.test/sml-m/";

// Serves the directory of the site.  Faults are texts of it that are served changed: for
// a file's name a function from its text to another.
export async function madeInternet(site, faults = {}) {
  // The files of the site that were asked for, and what else was: another site's address,
  // or a file that the site has not.
  const files = [];
  const strange = [];
  // The files that are slow in coming, each with what its answer waits for.
  const late = new Map();
  // Files that the test has beside those of the site.
  const added = new Map();
  const server = createServer(async (request, response) => {
    const { host, pathname } = new URL(request.url, `http://${request.headers.host}`);
    const root = new URL(PAGE);
    const isOwn = host === root.host && pathname.startsWith(root.pathname);
    const name = pathname.slice(root.pathname.length).replace(/(?:^|(?<=\/))$/, "index.html");
    let bytes;
    try {
      if (isOwn) bytes = added.get(name) ?? readFileSync(join(site, name));
    } catch {
      // Said below: the site has no such file.
    }
    if (bytes === undefined) {
      strange.push(`${request.method} ${host === root.host ? pathname : `http://${host}${pathname}`}`);
      response.writeHead(404).end();
      return;
    }
    files.push(name);
    await late.get(name);
    response.setHeader("content-type", KINDS[extname(name)] ?? "application/octet-stream");
    response.setHeader("cache-control", "max-age=600");
    response.end(faults[name] === undefined ? bytes : faults[name](bytes.toString()));
  });
  // WebKit asks a proxy for a way to each host, and then speaks as if to the host itself.
  server.on("connect", (request, socket) => {
    if (request.url === `${new URL(PAGE).host}:80`) {
      socket.write("HTTP/1.1 200 OK\r\n\r\n");
      server.emit("connection", socket);
      return;
    }
    strange.push(`a way to ${request.url}`);
    socket.destroy();
  });
  await new Promise((listening) => server.listen(0, "127.0.0.1", listening));
  return {
    port: server.address().port, files, strange,
    // Holds a file of the site back, until the function that is given is called.
    holdBack(name) {
      const { promise, resolve } = Promise.withResolvers();
      late.set(name, promise);
      return resolve;
    },
    add: (name, bytes) => void added.set(name, bytes),
    // Serves a text of the site changed from now on.
    change: (name, fault) => { faults = { ...faults, [name]: fault }; },
    close() {
      server.closeAllConnections();
      server.close();
    },
  };
}
