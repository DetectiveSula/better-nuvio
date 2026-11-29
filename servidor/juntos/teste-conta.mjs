// As rotas da Familia (conta.js) no workerd de verdade (`wrangler dev`): login
// do Nuvio por JWT ES256 (JWKS servida aqui mesmo), lista de salas da conta,
// entrada por id, bilhete que abre o websocket, renovacao e fim.
//
//   cd servidor/juntos && npm install && node --test teste-conta.mjs
import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { generateKeyPairSync, sign } from "node:crypto";
import http from "node:http";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import test, { after, before } from "node:test";

const PORTA = 8800 + Math.floor(Math.random() * 90);
const BASE = `http://127.0.0.1:${PORTA}`;
const CONTA = "0b7c6a1e-1111-4222-8333-944455556666";
const OUTRA = "0b7c6a1e-9999-4222-8333-944455556666";
const { privateKey, publicKey } = generateKeyPairSync("ec", { namedCurve: "P-256" });
const jwk = { ...publicKey.export({ format: "jwk" }), kid: "k1", alg: "ES256", use: "sig" };
let dev, jwksSrv, estado;

const b64 = (o) => Buffer.from(typeof o === "string" ? o : JSON.stringify(o)).toString("base64url");
function jwt(sub, extra = {}, chave = privateKey) {
  const h = b64({ alg: "ES256", kid: "k1", typ: "JWT" });
  const c = b64({ sub, role: "authenticated", exp: Math.floor(Date.now() / 1000) + 3600, iat: 1, ...extra });
  const s = sign("sha256", Buffer.from(h + "." + c), { key: chave, dsaEncoding: "ieee-p1363" });
  return `${h}.${c}.${s.toString("base64url")}`;
}
const dorme = (ms) => new Promise((r) => setTimeout(r, ms));

before(async () => {
  jwksSrv = http.createServer((q, r) => { r.setHeader("content-type", "application/json"); r.end(JSON.stringify({ keys: [jwk] })); });
  await new Promise((r) => jwksSrv.listen(0, "127.0.0.1", r));
  estado = mkdtempSync(join(process.env.TMPDIR || tmpdir(), "juntos-conta-"));
  dev = spawn(new URL("./node_modules/.bin/wrangler", import.meta.url).pathname,
    ["dev", "--port", String(PORTA), "--ip", "127.0.0.1", "--var", "SALA_SEGREDO:segredo-de-teste",
     "--var", `NUVIO_JWKS_URL:http://127.0.0.1:${jwksSrv.address().port}/jwks.json`, "--persist-to", estado],
    { cwd: new URL(".", import.meta.url).pathname, env: { ...process.env, WRANGLER_SEND_METRICS: "false" },
      stdio: ["ignore", "pipe", "pipe"] });
  let log = "";
  dev.stdout.on("data", (d) => { log += d; });
  dev.stderr.on("data", (d) => { log += d; });
  for (let i = 0; i < 120; i++) {
    try { if ((await fetch(BASE + "/saude")).ok) return; } catch {}
    await dorme(250);
  }
  throw new Error("wrangler dev nao subiu:\n" + log.slice(-2000));
});
after(() => { dev?.kill("SIGINT"); jwksSrv?.close(); try { rmSync(estado, { recursive: true, force: true }); } catch {} });

async function api(rota, { token, perfil, corpo } = {}) {
  const h = { "content-type": "application/json" };
  if (token) h.authorization = `Bearer ${token}`;
  if (perfil) h["x-nuvio-perfil"] = String(perfil);
  const r = await fetch(BASE + rota, { method: corpo ? "POST" : "GET", headers: h, body: corpo ? JSON.stringify(corpo) : undefined });
  return { status: r.status, d: await r.json().catch(() => null) };
}
// Abre o websocket com o bilhete e espera o snapshot da sala (ou o fechamento).
function conectar(ws, bilhete) {
  return new Promise((ok) => {
    const s = new WebSocket(`${ws}?b=${encodeURIComponent(bilhete)}`);
    const fim = setTimeout(() => ok({ s, erro: "tempo" }), 5000);
    s.onmessage = (e) => { const m = JSON.parse(e.data); if (m.t === "sala") { clearTimeout(fim); ok({ s, msg: m }); } };
    s.onclose = (e) => { clearTimeout(fim); ok({ s, fechou: e.code }); };
  });
}

const tok = jwt(CONTA), outro = jwt(OUTRA);
const sala = { ep: "tt7660850:3:4", titulo: "The Bear", poster: "https://img/x.jpg", pos: 100, espera: 20,
  familia: 1, imp: { durMs: 1800000, altura: 1080, bytes: 1, arquivo: "a.mkv", rotulo: "1080p" } };

test("sem login, login vencido, anonimo ou assinatura alheia: 401", async () => {
  assert.equal((await api("/v1/sala/familia")).status, 401);
  assert.equal((await api("/v1/sala/familia", { token: jwt(CONTA, { exp: 10 }) })).status, 401);
  assert.equal((await api("/v1/sala/familia", { token: jwt(CONTA, { is_anonymous: true }) })).status, 401);
  const alheia = generateKeyPairSync("ec", { namedCurve: "P-256" }).privateKey;
  assert.equal((await api("/v1/sala/familia", { token: jwt(CONTA, {}, alheia) })).status, 401);
});

test("a Familia ve, entra e assiste; outra conta nao", async () => {
  const c = await api("/v1/sala", { token: tok, perfil: 2, corpo: { ...sala, nome: "Henrique" } });
  assert.equal(c.status, 200, JSON.stringify(c.d));
  assert.match(c.d.id, /^[0-9a-f]{32}$/);
  assert.match(c.d.ws, /^ws:\/\/127\.0\.0\.1:\d+\/ws$/);

  // O anfitriao nao ve a propria sala; o perfil 3 e o principal a veem.
  assert.deepEqual((await api("/v1/sala/familia", { token: tok, perfil: 2 })).d.salas, []);
  for (const perfil of [3, undefined]) {
    const l = (await api("/v1/sala/familia", { token: tok, perfil })).d.salas;
    assert.equal(l.length, 1);
    assert.equal(l[0].id, c.d.id);
    assert.equal(l[0].perfil, 2);
    assert.equal(l[0].anfitriao.nome, "Henrique");
    assert.equal(l[0].titulo, "The Bear");
  }
  assert.deepEqual((await api("/v1/sala/familia", { token: outro })).d.salas, []);
  assert.equal((await api("/v1/sala/entrar", { token: outro, corpo: { id: c.d.id } })).status, 404);

  // O bilhete abre a sala de verdade: anfitriao primeiro, depois a Familia.
  const h = await conectar(c.d.ws, c.d.bilhete);
  assert.equal(h.msg?.t, "sala", JSON.stringify(h));
  const e = await api("/v1/sala/entrar", { token: tok, perfil: 3, corpo: { id: c.d.id, nome: "Ana" } });
  assert.equal(e.status, 200);
  assert.equal(e.d.resumo.anfitriao.nome, "Henrique");
  assert.equal(e.d.resumo.ep, "tt7660850:3:4");
  const g = await conectar(e.d.ws, e.d.bilhete);
  assert.equal(g.msg?.t, "sala", JSON.stringify(g));
  h.s.close(); g.s.close();

  // Renovar: so o anfitriao. Fim: a sala sai da lista.
  assert.equal((await api("/v1/sala/vivo", { token: tok, perfil: 3, corpo: { id: c.d.id } })).status, 404);
  assert.equal((await api("/v1/sala/vivo", { token: tok, perfil: 2, corpo: { id: c.d.id } })).status, 200);
  await api("/v1/sala/fim", { token: tok, perfil: 3, corpo: { id: c.d.id } });
  assert.equal((await api("/v1/sala/familia", { token: tok, perfil: 3 })).d.salas.length, 1, "so o anfitriao encerra");
  await api("/v1/sala/fim", { token: tok, perfil: 2, corpo: { id: c.d.id } });
  assert.deepEqual((await api("/v1/sala/familia", { token: tok, perfil: 3 })).d.salas, []);
});

test("anfitriao que perdeu a linha (TV parada) volta para a lista ao renovar", async () => {
  const c = await api("/v1/sala", { token: tok, perfil: 5, corpo: { ...sala, nome: "Leo" } });
  await api("/v1/sala/fim", { token: tok, perfil: 5, corpo: { id: c.d.id } });   // a linha sumiu
  assert.equal((await api("/v1/sala/vivo", { token: tok, perfil: 5, corpo: { id: c.d.id } })).status, 404);
  const v = await api("/v1/sala/vivo", { token: tok, perfil: 5,
    corpo: { id: c.d.id, ep: "tt7660850:3:4", titulo: "The Bear", nome: "Leo" } });
  assert.equal(v.status, 200);
  const l = (await api("/v1/sala/familia", { token: tok, perfil: 3 })).d.salas.filter((x) => x.perfil === 5);
  assert.equal(l.length, 1);
  assert.equal(l[0].id, c.d.id);
  assert.equal(l[0].anfitriao.nome, "Leo");
  // Outro perfil nao renova (nem recoloca) a sala de ninguem.
  assert.equal((await api("/v1/sala/vivo", { token: tok, perfil: 3,
    corpo: { id: c.d.id, ep: "tt7660850:3:4" } })).status, 404);
  await api("/v1/sala/fim", { token: tok, perfil: 5, corpo: { id: c.d.id } });
});

test("um perfil, uma sala: dar play noutra coisa troca a da lista", async () => {
  const a = await api("/v1/sala", { token: tok, perfil: 4, corpo: { ...sala, nome: "Bia" } });
  const b = await api("/v1/sala", { token: tok, perfil: 4, corpo: { ...sala, ep: "tt0903747:1:1", nome: "Bia" } });
  const l = (await api("/v1/sala/familia", { token: tok, perfil: 3 })).d.salas;
  assert.deepEqual(l.filter((s) => s.perfil === 4).map((s) => s.id), [b.d.id]);
  assert.notEqual(a.d.id, b.d.id);
  assert.equal((await api("/v1/sala", { token: tok, perfil: 4, corpo: { ...sala, ep: "nada" } })).status, 400);
});
