// Goose compiles at most 256 files, so this groups the ones whose private names don't clash.
import { existsSync, mkdirSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from "node:fs";
import { dirname, join, normalize, relative } from "node:path";

type Names = {
  own: Set<string>;
  macros: Set<string>;
  tokens: Set<string>;
  headers: Set<string>;
  alone: boolean;
  bytes: number;
};

const root = join(import.meta.dir, "..");
const most = 256;
const spare = 16;
const sizeLimit = 60_000;

const walk = (dir: string, end: string): string[] =>
  readdirSync(join(root, dir))
    .sort()
    .flatMap((name) => {
      const path = `${dir}/${name}`;
      return statSync(join(root, path)).isDirectory() ? walk(path, end) : path.endsWith(end) ? [path] : [];
    });

const strip = (text: string) =>
  text.replace(/\/\*[\s\S]*?\*\/|\/\/[^\n]*|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'/g, (s) =>
    s[0] === "/" ? " " : s[0] === '"' ? '""' : "0",
  );

const enumNames = (body: string) =>
  body
    .split(",")
    .map((s) => s.trim().match(/^([A-Za-z_]\w*)/)?.[1])
    .filter((s): s is string => !!s);

const declared = (code: string) => {
  const own = new Set<string>();
  const macros = new Set([...code.matchAll(/^[ \t]*#[ \t]*define[ \t]+(\w+)/gm)].map((m) => m[1]!));
  const plain = code.replace(/^[ \t]*#(?:[^\n]*\\\n)*[^\n]*/gm, "");
  let depth = 0;
  let start = 0;
  let flat = "";
  for (let i = 0; i < plain.length; i++) {
    const c = plain[i]!;
    if (c === "{") {
      if (!depth) flat += "{}";
      depth++;
      continue;
    }
    if (c === "}") {
      depth--;
      if (depth) continue;
      const chunk = plain.slice(start, i + 1);
      const rest = plain.slice(i + 1).match(/^\s*([^\s])/)?.[1];
      const body = /\)\s*\{\}$/.test(flat.trim());
      if (!body && rest) continue;
      name(flat, chunk);
      flat = "";
      start = i + 1;
      continue;
    }
    if (depth) continue;
    flat += c;
    if (c === ";") {
      name(flat, plain.slice(start, i + 1));
      flat = "";
      start = i + 1;
    }
  }
  function name(head: string, chunk: string) {
    for (const m of chunk.matchAll(/\benum\s*(?:\w+\s*)?\{([^}]*)\}/g))
      if (!/^\s*static[^{]*\)\s*\{/.test(chunk)) enumNames(m[1]!).forEach((n) => own.add(n));
    for (const m of head.matchAll(/\b(struct|enum|union)\s+(\w+)\s*\{\}/g)) own.add(`${m[1]} ${m[2]}`);
    if (/^\s*typedef\b/.test(head)) {
      const pointer = head.match(/\(\s*\*\s*(\w+)\s*\)\s*\(/)?.[1];
      const last = pointer ?? head.match(/(\w+)\s*(?:\[[^\]]*\]\s*)*;\s*$/)?.[1];
      if (last) own.add(last);
      return;
    }
    if (!/^\s*(?:_Thread_local\s+)?static\b/.test(head)) return;
    const call = head.match(/^[^=(;]*?\b(\w+)\s*\(/)?.[1];
    if (call && !/^\s*static[^(]*\(\s*\*/.test(head)) {
      own.add(call);
      return;
    }
    const pointer = head.match(/\(\s*\*\s*(\w+)/)?.[1];
    if (pointer) own.add(pointer);
    head
      .replace(/\{\}/g, "")
      .replace(/\([^()]*\)/g, "")
      .split(",")
      .forEach((part) => {
        const n = part
          .replace(/=[\s\S]*/, "")
          .replace(/\[[^\]]*\]/g, "")
          .match(/(\w+)\s*;?\s*$/)?.[1];
        if (n) own.add(n);
      });
  }
  return { own, macros };
};

const read = (path: string) => readFileSync(join(root, path), "utf8");
const cache = new Map<
  string,
  { own: Set<string>; macros: Set<string>; includes: string[]; system: string[] }
>();
const facts = (path: string) => {
  const known = cache.get(path);
  if (known) return known;
  const text = read(path);
  const quoted = [...text.matchAll(/^[ \t]*#[ \t]*include[ \t]+"([^"]+)"/gm)].map((m) =>
    normalize(join(dirname(path), m[1]!)),
  );
  const system = [...text.matchAll(/^[ \t]*#[ \t]*include[ \t]+<([^>]+)>/gm)].map((m) => m[1]!);
  const made = {
    ...declared(strip(text)),
    includes: quoted.filter((f) => existsSync(join(root, f))),
    system,
  };
  cache.set(path, made);
  return made;
};

const closure = (path: string, seen = new Set<string>()): Set<string> => {
  for (const next of facts(path).includes)
    if (!seen.has(next)) {
      seen.add(next);
      closure(next, seen);
    }
  return seen;
};

// Headers that define no surprising macros on any system.
const calm =
  /^(vivid(\/.*|\.h)|math|stdarg|stdatomic|stdbool|stddef|stdint|stdio|stdlib|string|limits|float|time|errno|ctype|inttypes)(\.h)?$/;

const describe = (path: string): Names => {
  const text = read(path);
  const headers = closure(path);
  const system = [path, ...headers].flatMap((f) => facts(f).system);
  const own = new Set(facts(path).own);
  return {
    own,
    macros: new Set(facts(path).macros),
    tokens: new Set(strip(text).match(/[A-Za-z_]\w*/g) ?? []),
    headers,
    alone:
      /^src\/(platform|gpu)\//.test(path) ||
      /^[ \t]*#[ \t]*define[ \t]+_\w+/m.test(text) ||
      system.some((h) => !calm.test(h.replace(/\.h$/, "")) && !calm.test(h)),
    bytes: text.length,
  };
};

const meets = (a: Iterable<string>, b: Set<string>) => {
  for (const x of a) if (b.has(x)) return true;
  return false;
};
const headerNames = (n: Names, without: Set<string>) =>
  [...n.headers].filter((h) => !without.has(h)).flatMap((h) => [...facts(h).own, ...facts(h).macros]);
const clash = (a: Names, b: Names) => {
  if (meets(a.own, b.own) || meets(a.macros, b.tokens) || meets(b.macros, a.tokens)) return true;
  const left = headerNames(a, b.headers),
    right = headerNames(b, a.headers);
  return (
    meets(left, new Set(right)) ||
    meets(left, new Set([...b.own, ...b.macros])) ||
    meets(right, new Set([...a.own, ...a.macros]))
  );
};

const area = (path: string) =>
  path
    .split("/")
    .slice(1, path.startsWith("src/kit/") ? 3 : 2)
    .join("/");

type Unit = { area: string; files: string[]; names: Names[]; bytes: number };
const units: Unit[] = [];
const lonely: string[] = [];
for (const path of walk("src", ".c")) {
  const n = describe(path);
  if (n.alone) {
    lonely.push(path);
    continue;
  }
  const place = units.find(
    (u) => u.area === area(path) && u.bytes + n.bytes <= sizeLimit && !u.names.some((o) => clash(o, n)),
  );
  if (place) {
    place.files.push(path);
    place.names.push(n);
    place.bytes += n.bytes;
  } else units.push({ area: area(path), files: [path], names: [n], bytes: n.bytes });
}

const files = new Map<string, string>();
const listed = [...lonely];
const counts = new Map<string, number>();
for (const u of units) {
  if (u.files.length === 1) {
    listed.push(u.files[0]!);
    continue;
  }
  const at = (counts.get(u.area) ?? 0) + 1;
  counts.set(u.area, at);
  const path = `units/${u.area}${at}.c`;
  files.set(
    path,
    `/* Made by tools/units.ts. */\n${u.files.map((f) => `#include "${relative(dirname(path), f)}"\n`).join("")}`,
  );
  listed.push(path);
}
listed.sort();

const total = walk("src", ".c").length;
if (listed.length > most)
  throw new Error(`${total} files need ${listed.length} units, and Goose takes ${most}`);

const manifest = read("goose.yaml");
const block = `  sources: # Made by tools/units.ts.\n${listed.map((f) => `    - ${f}\n`).join("")}`;
const next = manifest
  .replace(/ {2}sources:[^\n]*\n(?: {4}- [^\n]*\n)*/, "")
  .replace(/(\n {2}includes:\n(?: {4}- [^\n]*\n)+)/, `$1${block}`);

const old = existsSync(join(root, "units")) ? walk("units", ".c") : [];
const stale = old.filter((f) => !files.has(f));
const changed = [...files].filter(([f, text]) => !existsSync(join(root, f)) || read(f) !== text);
if (process.argv.includes("--check")) {
  if (stale.length || changed.length || next !== manifest) {
    console.error("The units are out of date. Run bun tools/units.ts");
    process.exit(1);
  }
  console.log("Units are up to date");
} else {
  for (const f of stale) rmSync(join(root, f));
  for (const [f, text] of changed) {
    mkdirSync(dirname(join(root, f)), { recursive: true });
    writeFileSync(join(root, f), text);
  }
  if (next !== manifest) writeFileSync(join(root, "goose.yaml"), next);
  console.log(
    `${total} files in ${listed.length} compiler runs, of at most ${most}${listed.length > most - spare ? ". That is close to the limit" : ""}`,
  );
}
