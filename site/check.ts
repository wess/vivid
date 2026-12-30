import { join, resolve } from "node:path";
import { Glob } from "bun";
import { stat } from "node:fs/promises";
import { manual } from "./layout";

const root = resolve(import.meta.dir, "..");
const dir = join(root, "build/site");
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

const [catalog, api] = await Promise.all(["components", "api"].map((page) => Bun.file(join(root, `docs/${page}.md`)).text()));
const headers = [...new Glob("**/*.h").scanSync(join(root, "include"))].sort();
let components = 0;
for (const header of headers) {
  if (!api.includes(`(../include/${header})`)) missing.push(`docs/api.md: no link to ${header}`);
  if (!header.startsWith("vivid/kit/")) continue;
  const source = await Bun.file(join(root, "include", header)).text();
  for (const [, name] of source.matchAll(/^#define (\w+)\(\.\.\.\) VV_MAKE(?:_TEXT)?\(/gm)) {
    components++;
    if (!catalog.includes("\x60" + name + "\x60")) missing.push(`docs/components.md: ${name} from ${header} is missing`);
  }
}
if (!components) missing.push("No components found in include/vivid/kit.");

const search = await Bun.file(join(dir, "search.json")).json();
if (search.length !== pages.length - 1 || search.some((entry: { url: string }) => !html.has(entry.url))) {
  missing.push("Search index does not match the manual.");
}
const archive = Bun.spawnSync(["tar", "-tzf", join(dir, "downloads/vivid.tar.gz")]);
const entries = new Set(archive.stdout.toString().trim().split("\n"));
if (archive.exitCode !== 0 || !["goose.yaml", "include/vivid.h", "include/vivid/layout.h", "tools/platform",
                              "tools/view", "tools/vv/main.c", "site/tutorial/main.vv",
                              "examples/kitchensink/src/main.c", "examples/gallery/src/main.c", "assets/lucide/lucide.ttf",
                              "units/kit/text1.c", "LICENSE", "notices.md", "changelog.md"].every((path) => entries.has(path))) {
  missing.push("Source archive is missing build inputs.");
}
if (missing.length) throw new Error(missing.join("\n"));
console.log(`Checked ${pages.length} pages, ${components} components, ${headers.length} headers, project-relative links, the search index, and the source archive`);
