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
// The site's address, for a browser that has this server as its proxy.
export const PAGE = "http://page.test/";

// Serves the directory of the site.  Faults are texts of it that are served changed: for
// a file's name a function from its text to another.
export async function madeInternet(site, faults = {}) {
  // The files of the site that were asked for, and what else was: another site's address,
  // or a file that the site has not.
  const files = [];
  const strange = [];
  const server = createServer((request, response) => {
    const { host, pathname } = new URL(request.url, `http://${request.headers.host}`);
    const name = pathname === "/" ? "index.html" : pathname.slice(1);
    const isOwn = host === new URL(PAGE).host;
    let bytes;
    try {
      if (isOwn) bytes = readFileSync(join(site, name));
    } catch {
      // Said below: the site has no such file.
    }
    if (bytes === undefined) {
      strange.push(`${request.method} ${isOwn ? pathname : `http://${host}${pathname}`}`);
      response.writeHead(404).end();
      return;
    }
    files.push(name);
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
    close() {
      server.closeAllConnections();
      server.close();
    },
  };
}
