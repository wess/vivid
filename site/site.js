const chapters = document.querySelector("#chapters");
if (chapters) {
  const narrow = matchMedia("(max-width: 860px)");
  const sync = () => { chapters.open = !narrow.matches; };
  sync();
  narrow.addEventListener("change", sync);
}

const status = document.createElement("div");
status.className = "status";
status.setAttribute("role", "status");
document.body.append(status);
for (const pre of document.querySelectorAll("pre")) {
  const code = pre.querySelector("code");
  if (!code || !navigator.clipboard) continue;
  const box = document.createElement("div");
  box.className = "codebox";
  pre.replaceWith(box);
  const button = document.createElement("button");
  button.className = "copy";
  button.type = "button";
  button.textContent = "Copy";
  button.setAttribute("aria-label", "Copy code");
  let timer;
  button.addEventListener("click", async () => {
    clearTimeout(timer);
    try {
      await navigator.clipboard.writeText(code.textContent.trimEnd());
      button.textContent = "Copied";
      status.textContent = "Code copied to the clipboard.";
    } catch {
      const range = document.createRange();
      range.selectNodeContents(code);
      getSelection()?.removeAllRanges();
      getSelection()?.addRange(range);
      status.textContent = "Code selected. Copy it with your keyboard.";
    }
    timer = setTimeout(() => { button.textContent = "Copy"; }, 1700);
  });
  box.append(pre, button);
}

const search = document.querySelector("[data-search]");
if (search) {
  const field = search.querySelector("input");
  const results = search.querySelector("#searchlist");
  const index = new URL(search.dataset.search, location.href);
  let pages;
  let sequence = 0;

  search.hidden = false;
  const clear = () => {
    sequence++;
    results.replaceChildren();
    results.hidden = true;
  };

  function message(text) {
    const p = document.createElement("p");
    p.textContent = text;
    results.replaceChildren(p);
    results.hidden = false;
    status.textContent = text;
  }

  async function render() {
    const query = field.value.trim().toLowerCase();
    if (query.length < 2) { clear(); return; }
    const version = ++sequence;
    try {
      pages ??= fetch(index).then((response) => {
        if (!response.ok) throw new Error("Search index unavailable");
        return response.json();
      }).catch((error) => { pages = undefined; throw error; });
      const data = await pages;
      if (version !== sequence) return;
      const terms = query.split(/\s+/);
      const matches = data.filter((page) => {
        const content = page.text.toLowerCase();
        return terms.every((term) => content.includes(term));
      }).sort((a, b) => Number(b.title.toLowerCase().includes(query)) -
                       Number(a.title.toLowerCase().includes(query))).slice(0, 7);
      if (!matches.length) { message("No matching chapters."); return; }
      const list = document.createElement("ul");
      for (const page of matches) {
        const item = document.createElement("li");
        const link = document.createElement("a");
        link.href = new URL(page.url, index).href;
        link.textContent = page.title;
        item.append(link);
        list.append(item);
      }
      results.replaceChildren(list);
      results.hidden = false;
      status.textContent = matches.length + (matches.length === 1 ? " chapter found." : " chapters found.");
    } catch {
      if (version === sequence) message("Search is unavailable. Browse the manual chapters below.");
    }
  }

  field.addEventListener("input", render);
  field.addEventListener("search", render);
  search.addEventListener("submit", (event) => {
    event.preventDefault();
    results.querySelector("a")?.focus();
  });
  search.addEventListener("keydown", (event) => {
    if (event.key === "Escape") { clear(); field.focus(); }
    if (event.key === "ArrowDown" && event.target === field && !results.hidden) {
      event.preventDefault();
      results.querySelector("a")?.focus();
    }
  });
  document.addEventListener("pointerdown", (event) => { if (!search.contains(event.target)) clear(); });
}
