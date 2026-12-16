// node scripts/build-wasm.mjs [--site <path to cs-projects>] [--no-copy]
//
// Builds the WebAssembly module with the pinned Emscripten (web/EMSDK_VERSION),
// then copies polysynth.wasm and worklet.js into the portfolio site's
// public/wasm/synth/, with a build.json recording the commit they came from.
// The site commits those files: Vercel can't build C++.
//
// The site defaults to ../cs-projects next to this repo.
import { spawnSync } from "node:child_process";
import { copyFileSync, existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { homedir } from "node:os";
import { delimiter, dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), "..");
const pinnedVersion = readFileSync(join(repoRoot, "web", "EMSDK_VERSION"), "utf8").trim();

const args = process.argv.slice(2);
const siteArg = args.indexOf("--site");
const siteRoot = resolve(siteArg >= 0 ? args[siteArg + 1] : join(repoRoot, "..", "cs-projects"));
const copy = !args.includes("--no-copy");

function run(command, commandArgs, env, options = {}) {
  console.log(`> ${command} ${commandArgs.join(" ")}`);
  // No shell, so paths with spaces reach the tool intact.
  const result = spawnSync(command, commandArgs, { stdio: "inherit", env, cwd: repoRoot, ...options });
  if (result.status !== 0) {
    console.error(`\n"${command}" failed (exit ${result.status ?? result.signal}).`);
    process.exit(1);
  }
  return result;
}

/** The environment with the Emscripten SDK on PATH ($EMSDK, else ~/emsdk). */
function emsdkEnv() {
  const root = process.env.EMSDK || join(homedir(), "emsdk");
  if (!existsSync(join(root, "upstream", "emscripten"))) {
    console.error(`Emscripten SDK not found at ${root}. Install it or set EMSDK.`);
    process.exit(1);
  }
  const toolDirs = (sub) =>
    existsSync(join(root, sub)) ? readdirSync(join(root, sub)).map((d) => join(root, sub, d)) : [];
  const path = [root, join(root, "upstream", "emscripten"), ...toolDirs("python"), ...toolDirs("node")];
  const pathKey = Object.keys(process.env).find((k) => k.toUpperCase() === "PATH") ?? "PATH";
  return {
    ...process.env,
    EMSDK: root,
    EM_CONFIG: join(root, ".emscripten"),
    [pathKey]: [...path, process.env[pathKey]].join(delimiter),
  };
}

const env = emsdkEnv();
// emcc is a .bat on Windows, which only runs through a shell; pass one string.
const emcc = spawnSync("emcc --version", { env, encoding: "utf8", shell: true });
const version = /\) (\d+\.\d+\.\d+)/.exec(emcc.stdout ?? "")?.[1];
if (version !== pinnedVersion) {
  console.error(`Emscripten ${pinnedVersion} is required, found ${version ?? "none"}.`);
  console.error(`Run: emsdk install ${pinnedVersion} && emsdk activate ${pinnedVersion}`);
  process.exit(1);
}

run("cmake", ["--preset", "wasm"], env);
run("cmake", ["--build", "--preset", "wasm"], env);

if (!copy) {
  process.exit(0);
}
if (!existsSync(join(siteRoot, "package.json"))) {
  console.error(`No site at ${siteRoot}. Pass --site <path>, or --no-copy to only build.`);
  process.exit(1);
}

const outDir = join(siteRoot, "public", "wasm", "synth");
mkdirSync(outDir, { recursive: true });
copyFileSync(join(repoRoot, "build", "wasm", "web", "polysynth.wasm"), join(outDir, "polysynth.wasm"));
// LF endings whatever the checkout uses, so local and CI copies match byte for byte.
const worklet = readFileSync(join(repoRoot, "web", "worklet.js"), "utf8").replace(/\r\n/g, "\n");
writeFileSync(join(outDir, "worklet.js"), worklet);

const git = (gitArgs) => spawnSync("git", gitArgs, { cwd: repoRoot, encoding: "utf8" }).stdout.trim();
const build = {
  repository: "https://github.com/jcteeters/polysynth",
  commit: git(["rev-parse", "HEAD"]),
  dirty: git(["status", "--porcelain", "--", "core", "web"]) !== "",
  emscripten: version,
};
writeFileSync(join(outDir, "build.json"), JSON.stringify(build, null, 2) + "\n");
console.log(`\nWrote polysynth.wasm, worklet.js and build.json to ${outDir}`);
