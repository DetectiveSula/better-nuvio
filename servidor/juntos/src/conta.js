// FAMILIA NUM WORKER SO (dono, 29/11/2026): as builds do dono saem sem o
// social, entao o nuvio-juntos faz sozinho o que o nuvio-recomendacoes fazia
// para o Watch Together — conferir o login do Nuvio, listar as salas vivas dos
// outros perfis da conta e assinar o bilhete. Sem banco: a lista de salas de
// cada conta mora num Durable Object `Familia` (um por conta).
//
//   POST /v1/sala          {ep, titulo, poster, imp, pos, nome, av} -> {id, codigo, bilhete, ws, web}
//   POST /v1/sala/entrar   {id, nome, av}  -> {id, bilhete, ws, web, resumo}
//   GET  /v1/sala/familia                  -> {salas: [{id, ep, titulo, poster, imp, perfil, anfitriao, criado}]}
//   POST /v1/sala/vivo     {id}  anfitriao: a sala segue viva (3 min)
//   POST /v1/sala/fim      {id}  anfitriao: a sala acabou
//
// Identidade: Authorization: Bearer <JWT do Nuvio> (ES256, conferido pela
// JWKS publica do Nuvio) + X-Nuvio-Perfil: <n> (sem ele, o perfil principal).
// So a MESMA conta ve e entra nas salas: a conta ja prova que e familia.
import { DurableObject } from "cloudflare:workers";
import { assinar, nonce } from "./bilhete.js";
import { limparImpressao } from "./logica.js";

const SALA_TTL = 12 * 3600;     // o mesmo teto da Sala
const SALA_VIVO_S = 180;        // a TV do anfitriao renova a cada 60 s
const BILHETE_TV_S = 60;
const CRIAR_HORA = 30;          // salas novas por perfil por hora
const JWKS_PADRAO = "https://api.nuvio.tv/auth/v1/.well-known/jwks.json";
const JWKS_TTL = 6 * 3600;
const COD_ALFA = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

const contaDe = (id) => String(id || "").replace(/^(nuvio:[^:]+):\d{1,2}$/, "$1");
const perfilDe = (id) => { const m = /^nuvio:[^:]+:(\d{1,2})$/.exec(id); return m ? Number(m[1]) : 1; };
const idNovo = () => [...crypto.getRandomValues(new Uint8Array(16))].map((x) => x.toString(16).padStart(2, "0")).join("");
const codigoNovo = () => [...crypto.getRandomValues(new Uint8Array(6))].map((x) => COD_ALFA[x & 31]).join("");
const texto = (s, n) => (typeof s === "string" ? s : "").replace(/[\u0000-\u001f\u007f]/g, " ").trim().slice(0, n);
const https = (s, n) => (typeof s === "string" && /^https:\/\/[^\s"'<>]+$/.test(s) ? s.slice(0, n) : "");

// ---------------------------------------------------------------- JWT do Nuvio
function b64bytes(s) {
  const t = s.replace(/-/g, "+").replace(/_/g, "/");
  return Uint8Array.from(atob(t + "===".slice((t.length + 3) % 4)), (c) => c.charCodeAt(0));
}
const b64json = (s) => JSON.parse(new TextDecoder().decode(b64bytes(s)));

// Por isolate. Chave desconhecida rebusca no maximo 1x por minuto.
const jwks = { url: "", chaves: [], expira: 0, rebusca: 0 };
async function chavesNuvio(env, kid, t) {
  const url = env.NUVIO_JWKS_URL || JWKS_PADRAO;
  const vigente = jwks.url === url && jwks.expira > t;
  if (vigente && jwks.chaves.some((k) => k.kid === kid)) return jwks.chaves;
  if (vigente && t - jwks.rebusca < 60) return jwks.chaves;
  const r = await fetch(url, { headers: { "user-agent": "nuvio-juntos" } });
  if (!r.ok) throw new Error("jwks " + r.status);
  const d = await r.json();
  const chaves = (Array.isArray(d?.keys) ? d.keys : []).filter((k) => k?.kty === "EC" && k.crv === "P-256" &&
    typeof k.kid === "string" && (!k.alg || k.alg === "ES256") && (!k.use || k.use === "sig") && !k.d);
  if (!chaves.length) throw new Error("jwks vazia");
  Object.assign(jwks, { url, chaves, expira: t + JWKS_TTL, rebusca: t });
  return chaves;
}

// {id, conta} ou null. 0 = servico de chaves fora (503, nao 401).
export async function quemE(req, env, t) {
  const m = /^Bearer\s+([\w-]+\.[\w-]+\.[\w-]+)$/.exec(req.headers.get("authorization") || "");
  if (!m) return null;
  const [h64, c64, s64] = m[1].split(".");
  let h, c;
  try { h = b64json(h64); c = b64json(c64); } catch { return null; }
  if (h.alg !== "ES256" || typeof h.kid !== "string" || typeof c.sub !== "string" ||
      !/^[0-9a-f-]{36}$/i.test(c.sub) || !Number.isFinite(c.exp) || c.exp <= t || c.is_anonymous === true ||
      (c.role && c.role !== "authenticated")) return null;
  let chaves;
  try { chaves = await chavesNuvio(env, h.kid, t); } catch { return 0; }
  const jwk = chaves.find((k) => k.kid === h.kid);
  if (!jwk) return null;
  try {
    const key = await crypto.subtle.importKey("jwk", jwk, { name: "ECDSA", namedCurve: "P-256" }, false, ["verify"]);
    const ok = await crypto.subtle.verify({ name: "ECDSA", hash: "SHA-256" }, key, b64bytes(s64),
      new TextEncoder().encode(h64 + "." + c64));
    if (!ok) return null;
  } catch { return null; }
  const conta = `nuvio:${c.sub.toLowerCase()}`;
  const p = (req.headers.get("x-nuvio-perfil") || "").trim();
  const n = /^\d{1,2}$/.test(p) ? Number(p) : 0;
  return { conta, id: n >= 1 && n <= 32 ? `${conta}:${n}` : conta };
}

// ---------------------------------------------------------------- Familia (DO)
// Uma por conta. Guarda so as salas vivas: { id: {anf, nome, av, ep, titulo,
// poster, imp, codigo, criado, expira} } e a contagem de criacao por hora.
export class Familia extends DurableObject {
  async ler() { return (await this.ctx.storage.get("f")) || { salas: {}, criou: {} }; }
  async gravar(f, t) {
    for (const [k, s] of Object.entries(f.salas)) if (s.expira <= t) delete f.salas[k];
    for (const [k, v] of Object.entries(f.criou)) if (v.hora !== Math.floor(t / 3600)) delete f.criou[k];
    await this.ctx.storage.put("f", f);
    // Acorda sozinha para esquecer salas vencidas (TV desligada sem /fim).
    const prox = Math.min(...Object.values(f.salas).map((s) => s.expira), Infinity);
    if (prox !== Infinity) await this.ctx.storage.setAlarm(prox * 1000 + 1000);
    else await this.ctx.storage.deleteAll();
  }
  async alarm() { const t = Math.floor(Date.now() / 1000); await this.gravar(await this.ler(), t); }

  async criar(sala, t) {
    const f = await this.ler();
    const h = Math.floor(t / 3600);
    const c = f.criou[sala.anf]?.hora === h ? f.criou[sala.anf] : { hora: h, n: 0 };
    if (c.n >= CRIAR_HORA) return false;
    f.criou[sala.anf] = { hora: h, n: c.n + 1 };
    // Um perfil assiste uma coisa por vez: a sala velha dele sai da lista.
    for (const [k, s] of Object.entries(f.salas)) if (s.anf === sala.anf) delete f.salas[k];
    f.salas[sala.id] = sala;
    await this.gravar(f, t);
    return true;
  }
  async achar(id, t) {
    const s = (await this.ler()).salas[id];
    return s && s.expira > t ? s : null;
  }
  async listar(eu, t) {
    const f = await this.ler();
    return Object.values(f.salas).filter((s) => s.expira > t && s.anf !== eu)
      .sort((a, b) => b.criado - a.criado).slice(0, 10);
  }
  // `volta`: a linha que a TV manda junto (ep, titulo...). A TV do anfitriao que
  // ficou mais de 3 min sem renovar (app em segundo plano, travou) perdeu a
  // linha, mas a sala dela continua: com isto ela volta para a lista.
  async vivo(id, anf, t, volta) {
    const f = await this.ler();
    let s = f.salas[id];
    if (s && s.anf !== anf) return false;
    if (!s || s.expira <= t) {
      if (!volta) return false;
      for (const [k, o] of Object.entries(f.salas)) if (o.anf === anf) delete f.salas[k];
      s = f.salas[id] = { ...volta, id, anf, criado: t, expira: t };
    }
    s.expira = Math.min(s.criado + SALA_TTL, t + SALA_VIVO_S);
    await this.gravar(f, t);
    return true;
  }
  async fim(id, anf, t) {
    const f = await this.ler();
    if (f.salas[id]?.anf === anf) { delete f.salas[id]; await this.gravar(f, t); }
  }
}

// ---------------------------------------------------------------- rotas
const CORS = {
  "access-control-allow-origin": "*",
  "access-control-allow-methods": "GET, POST, OPTIONS",
  "access-control-allow-headers": "authorization, content-type, x-nuvio-auth, x-nuvio-perfil",
  "access-control-max-age": "86400",
};
const json = (d, status = 200) => Response.json(d, { status, headers: { ...CORS, "cache-control": "no-store" } });
const erro = (m, status) => json({ erro: m }, status);

export async function rotaSala(req, env) {
  const url = new URL(req.url);
  const rota = url.pathname;
  if (rota !== "/v1/sala" && !rota.startsWith("/v1/sala/")) return null;
  if (req.method === "OPTIONS") return new Response(null, { status: 204, headers: CORS });
  if (!env.SALA_SEGREDO) return erro("juntos indisponivel", 503);
  const t = Math.floor(Date.now() / 1000);
  const quem = await quemE(req, env, t);
  if (quem === 0) return erro("login indisponivel", 503);
  if (!quem) return erro("login", 401);
  let corpo = {};
  if (req.method === "POST") {
    try { corpo = await req.json(); } catch { return erro("json", 400); }
    if (!corpo || typeof corpo !== "object") return erro("json", 400);
  }
  const fam = env.FAMILIA.get(env.FAMILIA.idFromName(quem.conta));
  const base = url.origin;
  const enderecos = { ws: base.replace(/^http/, "ws") + "/ws", web: base + "/j/" };
  const nome = texto(corpo.nome, 64) || `Profile ${perfilDe(quem.id)}`;
  const av = https(corpo.av, 300);   // o bilhete vai na URL do websocket
  const bilhete = (sala, papel, extra = {}) => assinar(env.SALA_SEGREDO,
    { sala, pessoa: quem.id, nome, av, papel, exp: t + BILHETE_TV_S, n: nonce(), ...extra });
  const pub = (s) => ({ id: s.anf, nome: s.nome, av: s.av });

  if (rota === "/v1/sala" && req.method === "POST") {
    const ep = String(corpo.ep || "");
    if (!/^tt\d{1,10}(:\d{1,4}:\d{1,5})?$/.test(ep)) return erro("ep invalido", 400);
    const sala = {
      id: idNovo(), anf: quem.id, nome, av, ep, titulo: texto(corpo.titulo, 120), poster: https(corpo.poster, 300),
      imp: limparImpressao(corpo.imp), codigo: codigoNovo(), criado: t, expira: t + SALA_VIVO_S,
    };
    if (!(await fam.criar(sala, t))) return erro("limite", 429);
    const pos = Number.isFinite(corpo.pos) ? Math.max(0, Math.min(86400, corpo.pos)) : 0;
    const espera = [10, 20, 60].includes(corpo.espera) ? corpo.espera : 20;
    const b = await bilhete(sala.id, "anfitriao", { cfg: { ep, titulo: sala.titulo, poster: sala.poster, imp: sala.imp,
      controle: "todos", espera, pos, codigo: sala.codigo } });
    return json({ id: sala.id, codigo: sala.codigo, bilhete: b, convidados: [], ...enderecos });
  }

  if (rota === "/v1/sala/entrar" && req.method === "POST") {
    const s = await fam.achar(String(corpo.id || ""), t);
    if (!s) return erro("sala desconhecida", 404);
    const resumo = { id: s.id, ep: s.ep, titulo: s.titulo, poster: s.poster, imp: s.imp, controle: "todos",
      anfitriao: pub(s) };
    const papel = s.anf === quem.id ? "anfitriao" : "convidado";
    return json({ id: s.id, ...(papel === "anfitriao" ? { codigo: s.codigo } : {}), bilhete: await bilhete(s.id, papel),
      pend: 0, resumo, ...enderecos });
  }

  if (rota === "/v1/sala/familia" && req.method === "GET") {
    const salas = (await fam.listar(quem.id, t)).map((s) => ({ id: s.id, ep: s.ep, titulo: s.titulo, poster: s.poster,
      imp: s.imp, perfil: perfilDe(s.anf), anfitriao: pub(s), criado: s.criado }));
    return json({ salas });
  }

  if (rota === "/v1/sala/vivo" && req.method === "POST") {
    const id = String(corpo.id || ""), ep = String(corpo.ep || "");
    const volta = /^[0-9a-f]{32}$/.test(id) && /^tt\d{1,10}(:\d{1,4}:\d{1,5})?$/.test(ep)
      ? { nome, av, ep, titulo: texto(corpo.titulo, 120), poster: https(corpo.poster, 300), imp: {}, codigo: codigoNovo() }
      : null;
    return (await fam.vivo(id, quem.id, t, volta)) ? json({ ok: 1 }) : erro("sala desconhecida", 404);
  }

  if (rota === "/v1/sala/fim" && req.method === "POST") {
    await fam.fim(String(corpo.id || ""), quem.id, t);
    return json({ ok: 1 });
  }
  return erro("rota desconhecida", 404);
}
