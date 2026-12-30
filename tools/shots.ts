// Fonts differ between systems, so only compare folders made on the same machine.
import { existsSync, mkdirSync, readFileSync, readdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { crc32, deflateSync, inflateSync } from "node:zlib";

type Picture = { width: number; height: number; rgba: Uint8Array };

const root = join(import.meta.dir, "..");
const gallery = "examples/gallery/src";
const read = (path: string) => readFileSync(join(root, path), "utf8");
const sources = (folder: string, end: string) =>
  readdirSync(join(root, folder))
    .filter((f) => f.endsWith(end))
    .map((f) => read(join(folder, f)))
    .join("\n");
const list = read(`${gallery}/main.c`);
const shown = sources(`${gallery}/pages`, ".c") + list;
const pages = [...list.matchAll(/&page_(\w+)/g)].map((m) => m[1]!);
const title = (page: string) =>
  shown.match(new RegExp(`page_${page}\\s*=\\s*\\{\\s*(?:\\.name\\s*=\\s*)?"([^"]+)"`))?.[1] ?? page;
const names = new Map(pages.map((page) => [page, title(page)]));

// Draws nothing by itself.
const unseen = new Set(["ResizeHandles"]);
const missing = [...sources("include/vivid/kit", ".h").matchAll(/^#define ([A-Z][a-z]\w*)\(\.\.\.\)/gm)]
  .map((m) => m[1]!)
  .filter(
    (name) => !unseen.has(name) && !new RegExp(`\\b(${name}|vivid_${name.toLowerCase()})\\(`).test(shown),
  );
if (missing.length) {
  console.error(`The gallery doesn't show ${missing.join(", ")}`);
  process.exit(1);
}

const decode = (path: string): Picture => {
  const file = readFileSync(path);
  const width = file.readUInt32BE(16),
    height = file.readUInt32BE(20),
    kind = file[25];
  if (file[24] !== 8 || (kind !== 6 && kind !== 2)) throw new Error(`${path} isn't an 8-bit color PNG`);
  const parts: Buffer[] = [];
  for (let at = 8; at < file.length;) {
    const size = file.readUInt32BE(at);
    if (file.toString("latin1", at + 4, at + 8) === "IDAT") parts.push(file.subarray(at + 8, at + 8 + size));
    at += size + 12;
  }
  const raw = inflateSync(Buffer.concat(parts)),
    step = kind === 6 ? 4 : 3,
    stride = width * step;
  const lines = new Uint8Array(stride * height),
    rgba = new Uint8Array(width * height * 4).fill(255);
  for (let y = 0; y < height; y++) {
    const filter = raw[y * (stride + 1)]!;
    if (!filter) {
      lines.set(raw.subarray(y * (stride + 1) + 1, (y + 1) * (stride + 1)), y * stride);
      continue;
    }
    for (let x = 0; x < stride; x++) {
      const left = x >= step ? lines[y * stride + x - step]! : 0;
      const up = y ? lines[(y - 1) * stride + x]! : 0;
      const corner = y && x >= step ? lines[(y - 1) * stride + x - step]! : 0;
      const p = left + up - corner,
        a = Math.abs(p - left),
        b = Math.abs(p - up),
        c = Math.abs(p - corner);
      const guess = [0, left, up, (left + up) >> 1, a <= b && a <= c ? left : b <= c ? up : corner][filter]!;
      lines[y * stride + x] = raw[y * (stride + 1) + 1 + x]! + guess;
    }
  }
  if (step === 4) return { width, height, rgba: lines };
  for (let i = 0; i < width * height; i++)
    for (let k = 0; k < step; k++) rgba[i * 4 + k] = lines[i * step + k]!;
  return { width, height, rgba };
};

const encode = ({ width, height, rgba }: Picture) => {
  const chunk = (name: string, data: Uint8Array) => {
    const body = Buffer.concat([Buffer.from(name, "latin1"), data]),
      out = Buffer.alloc(body.length + 8);
    out.writeUInt32BE(data.length, 0);
    body.copy(out, 4);
    out.writeUInt32BE(crc32(body), body.length + 4);
    return out;
  };
  const head = Buffer.alloc(13);
  head.writeUInt32BE(width, 0);
  head.writeUInt32BE(height, 4);
  head.set([8, 6, 0, 0, 0], 8);
  const raw = Buffer.alloc((width * 4 + 1) * height);
  for (let y = 0; y < height; y++)
    raw.set(rgba.subarray(y * width * 4, (y + 1) * width * 4), y * (width * 4 + 1) + 1);
  return Buffer.concat([
    Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
    chunk("IHDR", head),
    chunk("IDAT", deflateSync(raw, { level: 1 })),
    chunk("IEND", new Uint8Array()),
  ]);
};

const differ = (a: Picture, b: Picture) => {
  const width = Math.max(a.width, b.width),
    height = Math.max(a.height, b.height),
    rgba = new Uint8Array(width * height * 4);
  let count = 0;
  for (let y = 0; y < height; y++)
    for (let x = 0; x < width; x++) {
      const both = x < a.width && x < b.width && y < a.height && y < b.height;
      const i = (y * a.width + x) * 4,
        j = (y * b.width + x) * 4,
        at = (y * width + x) * 4;
      const away = both
        ? Math.max(...[0, 1, 2, 3].map((k) => Math.abs(a.rgba[i + k]! - b.rgba[j + k]!)))
        : 255;
      const gray = both ? 200 + (b.rgba[j]! + b.rgba[j + 1]! + b.rgba[j + 2]!) / 14 : 255;
      if (away > 8) count++;
      rgba.set(away > 8 ? [230, 0, 60, 255] : [gray, gray, gray, 255], at);
    }
  return { count, picture: { width, height, rgba } };
};

const [folder, flag, before] = process.argv.slice(2);
if (!folder || (flag && (flag !== "--against" || !before))) {
  console.error("usage: bun tools/shots.ts FOLDER [--against FOLDER]");
  process.exit(2);
}
const program = process.env.VIVID_GALLERY ?? join(root, "examples/gallery/build/release/Gallery");
if (!existsSync(program)) {
  console.error("Build the gallery first: goose gallery");
  process.exit(2);
}
mkdirSync(folder, { recursive: true });
// A picture has at most 4096 pixels a side.
const height = 2000;
const jobs = pages.flatMap((page) =>
  ["light", "dark"].flatMap((look) =>
    [1, 2].flatMap((scale) =>
      ["a", "b", "c"].map((part, i) => ({
        page,
        look,
        scale,
        down: i * (height - 100),
        file: `${page}${look}${scale}${part}.png`,
      })),
    ),
  ),
);
const draw = async ({ page, look, scale, down, file }: (typeof jobs)[number]) => {
  const scroll = down ? ["--wheel", `700,1000,${down}`] : [];
  const run = Bun.spawn(
    [
      program,
      "--size",
      `1100x${height}`,
      "--appearance",
      look,
      "--press",
      names.get(page)!,
      ...scroll,
      "--scale",
      `${scale}`,
      "--png",
      join(folder, file),
    ],
    { stdout: "ignore", stderr: "pipe" },
  );
  if (await run.exited) throw new Error(`${page}: ${await new Response(run.stderr).text()}`);
  // Vivid doesn't compress its pictures.
  writeFileSync(join(folder, file), encode(decode(join(folder, file))));
};
const queue = [...jobs];
await Promise.all(
  [1, 2, 3, 4].map(async () => {
    for (let job = queue.shift(); job; job = queue.shift()) await draw(job);
  }),
);
console.log(`${jobs.length} pictures in ${folder}`);

if (before) {
  let changed = 0;
  for (const { file } of jobs) {
    if (!existsSync(join(before, file))) {
      console.log(`${file}: new`);
      continue;
    }
    if (readFileSync(join(before, file)).equals(readFileSync(join(folder, file)))) continue;
    const { count, picture } = differ(decode(join(before, file)), decode(join(folder, file)));
    if (!count) continue;
    changed++;
    mkdirSync(join(folder, "changes"), { recursive: true });
    writeFileSync(join(folder, "changes", file), encode(picture));
    console.log(`${file}: ${count} pixels differ`);
  }
  console.log(changed ? `${changed} pictures changed. See ${join(folder, "changes")}` : "Nothing changed");
  process.exit(changed ? 1 : 0);
}
