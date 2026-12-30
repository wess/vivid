import { cp, mkdir } from "node:fs/promises";
import { join, resolve } from "node:path";
import { documentation, escapeHtml, manual, shell } from "./layout";

const root = resolve(import.meta.dir, "..");
const output = join(root, "build/site");
const files = ["goose.yaml", "readme.md", "changelog.md", "LICENSE", "notices.md", "include", "src", "units", "assets", "tools", "tests",
  "examples/kitchensink/goose.yaml", "examples/kitchensink/src", "examples/gallery/goose.yaml", "examples/gallery/src",
  "docs", "site", ".github/workflows/pages.yml", ".github/workflows/check.yml"];
const github = Bun.env.GITHUB_SERVER_URL || "https://github.com";
const repository = Bun.env.GITHUB_REPOSITORY || "";
const repo = /^[\w.-]+\/[\w.-]+$/.test(repository) ? github + "/" + repository : "";
const manifest = await Bun.file(join(root, "goose.yaml")).text();
const version = manifest.match(/^  version: "([\d.]+)"$/m)?.[1];
if (!version) throw new Error("Version missing from goose.yaml");

await Promise.all(["docs", "downloads", "assets"].map((dir) =>
  mkdir(join(output, dir), { recursive: true })));
const [program, view, config, home] = await Promise.all(
  ["tutorial/main.c", "tutorial/main.vv", "tutorial/goose.yaml", "home.html"].map((path) => Bun.file(join(import.meta.dir, path)).text()));
const archive = Bun.spawnSync(["tar", "-czf", join(output, "downloads/vivid.tar.gz"), "-C", root, ...files],
  { env: { ...Bun.env, COPYFILE_DISABLE: "1" }, stderr: "inherit" });
if (archive.exitCode !== 0) throw new Error("Unable to build the Vivid source archive");

function code(language: string, value: string) {
  return "\x60\x60\x60" + language + "\n" + value.trimEnd() + "\n\x60\x60\x60";
}

const search: Array<{ title: string; text: string; url: string }> = [];
for (const [slug] of manual.flatMap((group) => group.pages)) {
  const text = (await Bun.file(join(root, "docs", slug + ".md")).text())
    .replaceAll("<!-- include:program -->", code("c", program))
    .replaceAll("<!-- include:view -->", code("c", view))
    .replaceAll("<!-- include:manifest -->", code("yaml", config))
    .replace('goose add "$VIVID_REPO" --name vivid', repo
      ? `VIVID_REPO="${repo}.git"\ngoose add "$VIVID_REPO" --name vivid`
      : 'goose add "$VIVID_REPO" --name vivid');
  const title = text.match(/^# (.+)$/m)?.[1];
  if (!title) throw new Error("Page has no title: " + slug);
  const summary = text.split("\n\n")[1].replace(/\[([^\]]+)\]\([^)]+\)/g, "$1").replace(/\x60([^\x60]+)\x60/g, "$1");
  const body = Bun.markdown.html(text, { headings: { ids: true } })
    .replace(/href="([\w]+)\.md(#[^"]*)?"/g, 'href="$1.html$2"')
    .replaceAll('href="../include/', 'href="../downloads/include/')
    .replace('href="../site/tutorial/goose.yaml"', 'href="../downloads/goose.yaml"')
    .replace('href="../site/tutorial/main.c"', 'href="../downloads/counter.c"')
    .replace('href="../site/tutorial/main.vv"', 'href="../downloads/counter.vv" download');
  const headings = [...body.matchAll(/<h2 id="([^"]+)">(.+?)<\/h2>/g)]
    .map(([, id, label]) => ({ id, title: label.replace(/<[^>]+>/g, "") }));
  const plain = body.replace(/<[^>]*>/g, " ").replace(/\s+/g, " ");
  search.push({ title, text: plain, url: "docs/" + slug + ".html" });
  await Bun.write(join(output, "docs", slug + ".html"), shell({
    title, description: summary, body: documentation(slug, body, headings, repo),
    base: "../", repo, current: slug,
  }));
}

await Promise.all([
  cp(join(import.meta.dir, "assets"), join(output, "assets"), { recursive: true }),
  cp(join(import.meta.dir, "styles.css"), join(output, "styles.css")),
  cp(join(import.meta.dir, "site.js"), join(output, "site.js")),
  Bun.write(join(output, "index.html"), shell({
    title: "Vivid · Native UI in C", description: "Build native desktop interfaces on macOS, Windows, and Linux with Vivid and Goose.",
    body: home.replaceAll("{{version}}", escapeHtml(version)), base: "", repo,
  })),
  Bun.write(join(output, "search.json"), JSON.stringify(search)),
  Bun.write(join(output, "downloads/counter.c"), program),
  Bun.write(join(output, "downloads/counter.vv"), view),
  Bun.write(join(output, "downloads/goose.yaml"), config),
  cp(join(root, "include"), join(output, "downloads/include"), { recursive: true }),
]);
console.log(`Built Vivid ${version} and ${search.length} manual chapters at build/site`);
