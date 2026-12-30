export const manual = [
  { title: "Get started", pages: [
    ["index", "Overview"],
    ["install", "Install with Goose"],
    ["tutorial", "Build a counter"],
    ["kitchen", "Tour KitchenSink"],
  ] },
  { title: "User guide", pages: [
    ["views", "Views and layout"],
    ["components", "Components"],
    ["themes", "Themes"],
    ["input", "Input and state"],
    ["window", "Windows and menus"],
    ["forms", "Forms"],
    ["rendering", "Painting"],
    ["motion", "Motion"],
    ["media", "Pictures, video and web"],
    ["background", "Background work"],
    ["porting", "Come from GPUI or Guise"],
  ] },
  { title: "Ship an app", pages: [
    ["update", "Updates"],
    ["security", "Security"],
    ["performance", "Performance"],
    ["headless", "Headless tools"],
  ] },
  { title: "Reference", pages: [
    ["api", "C API"],
    ["platforms", "Platform setup"],
    ["troubleshooting", "Troubleshooting"],
    ["develop", "Work on Vivid"],
  ] },
] as const;

export function escapeHtml(value: string) {
  return value.replaceAll("&", "&amp;").replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;").replaceAll('"', "&quot;");
}

function brand(home: string) {
  return `<a class="brand" href="${home}" aria-label="Vivid home"><span class="mark" aria-hidden="true"><i></i><i></i><i></i></span><span>Vivid</span></a>`;
}

export function shell(options: {
  title: string; description: string; body: string; base: string; repo: string;
  current?: string;
}) {
  const { title, description, body, base, repo, current } = options;
  const home = base + "index.html";
  const docs = base + "docs/";
  const active = (page: string) => page === current ? ' aria-current="page"' : "";
  return `<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#151d28">
  <meta name="description" content="${escapeHtml(description)}">
  <title>${escapeHtml(title)}${current ? " · Vivid" : ""}</title>
  <link rel="icon" href="${base}assets/vivid.png">
  <link rel="stylesheet" href="${base}styles.css">
  <script type="module" src="${base}site.js"></script>
</head>
<body class="${current ? "guide" : "front"}">
  <a class="skip" href="#main">Skip to content</a>
  <header class="mast">
    <div class="wrap mastinner">
      ${brand(home)}
      <nav aria-label="Main navigation">
        <a href="${docs}index.html"${active("index")}>Docs</a>
        <a href="${docs}tutorial.html"${active("tutorial")}>Tutorial</a>
        <a href="${docs}install.html"${active("install")}>Goose setup</a>
        ${repo ? `<a class="repolink" href="${escapeHtml(repo)}">Source <span aria-hidden="true">↗</span></a>` : ""}
      </nav>
    </div>
  </header>
  ${body}
  <footer class="footer">
    <div class="wrap footinner">
      ${brand(home)}
      <nav aria-label="Footer">
        <a href="${docs}platforms.html">Platforms</a>
        <a href="${docs}api.html">API</a>
        <a href="${base}downloads/vivid.tar.gz" download>Source archive</a>
      </nav>
    </div>
  </footer>
</body>
</html>`;
}

export function documentation(slug: string, body: string, headings: Array<{ id: string; title: string }>,
                              repo: string) {
  const pages = manual.flatMap((group) => group.pages.map(([id, title]) => ({ id, title })));
  const index = pages.findIndex(({ id }) => id === slug);
  const around = (offset: number) => {
    const page = pages[index + offset];
    if (!page) return "";
    return `<a href="${page.id}.html"><small>${offset < 0 ? "Previous" : "Next"}</small>${page.title}</a>`;
  };
  const sidebar = manual.map(({ title, pages }) => `<div class="navgroup"><p>${title}</p>
    ${pages.map(([id, label]) => `<a href="${id}.html"${id === slug ? ' aria-current="page"' : ""}>${label}</a>`).join("")}</div>`).join("");
  return `<main class="wrap doclayout" id="main">
    <aside class="docside">
      <form class="search" role="search" data-search="../search.json" hidden>
        <label for="docsearch">Search the manual</label>
        <input type="search" id="docsearch" placeholder="Search docs" autocomplete="off" aria-controls="searchlist">
        <div id="searchlist" class="searchresults" hidden></div>
      </form>
      <details class="docnav" id="chapters" open>
        <summary>Manual chapters</summary>
        <nav class="navlinks" aria-label="Manual">${sidebar}</nav>
      </details>
    </aside>
    <article class="article">${body}
      <nav class="pagination" aria-label="Adjacent chapters">${around(-1)}${around(1)}</nav>
      ${repo ? `<p class="sourcepage"><a href="${escapeHtml(repo)}/blob/${escapeHtml(Bun.env.GITHUB_SHA || Bun.env.GITHUB_REF_NAME || "main")}/docs/${slug}.md">View this page’s source</a></p>` : ""}
    </article>
    ${headings.length > 1 ? `<nav class="toc" aria-label="On this page"><p>On this page</p>
      ${headings.map(({ id, title }) => `<a href="#${escapeHtml(id)}">${title}</a>`).join("")}</nav>` : ""}
  </main>`;
}
