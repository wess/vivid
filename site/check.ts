import { join, resolve } from "node:path";
import { stat } from "node:fs/promises";
import { manual } from "./layout";

const dir = resolve(import.meta.dir, "../build/site");
const origin = "https://example.test";
const base = "/vivid/";
const pages = ["index.html", ...manual.flatMap(({ pages }) => pages.map(([id]) => `docs/${id}.html`))];
const html = new Map(await Promise.all(pages.map(async (page) =>
  [page, await Bun.file(join(dir, page)).text()] as const)));
const missing: string[] = [];
for (const [page, content] of html) {
  for (const [, attribute, value] of content.matchAll(/\b(href|src|data-search)="([^"]+)"/g)) {
    const url = new URL(value, origin + base + page);
    if (url.origin !== origin) continue;
    const path = decodeURIComponent(url.pathname.slice(base.length));
    if (!url.pathname.startsWith(base) || !(await stat(join(dir, path)).catch(() => null))?.isFile()) {
      missing.push(`${page}: ${attribute}="${value}"`);
      continue;
    }
    if (url.hash && !html.get(path)?.includes(`id="${decodeURIComponent(url.hash.slice(1))}"`)) {
      missing.push(`${page}: missing target for ${value}`);
    }
  }
}

const search = await Bun.file(join(dir, "search.json")).json();
if (search.length !== pages.length - 1 || search.some((entry: { url: string }) => !html.has(entry.url))) {
  missing.push("Search index does not match the manual.");
}
const archive = Bun.spawnSync(["tar", "-tzf", join(dir, "downloads/vivid.tar.gz")]);
const entries = new Set(archive.stdout.toString().trim().split("\n"));
if (archive.exitCode !== 0 || !["goose.yaml", "include/vivid.h", "tools/platform",
                              "examples/kitchensink/src/main.c"].every((path) => entries.has(path))) {
  missing.push("Source archive is missing build inputs.");
}
if (missing.length) throw new Error(missing.join("\n"));
console.log(`Checked ${pages.length} pages, project-relative links, the search index, and the source archive`);
