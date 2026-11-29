// WATCH TOGETHER DE PONTA A PONTA, sem Cloudflare: a regra DE VERDADE da sala
// (servidor/juntos/src/logica.js, a mesma do Durable Object) atras de um TCP de
// linhas, e duas TVs DE VERDADE (tests/juntos_e2e.c, o juntos.c inteiro) com
// um player de mentira. O roteamento imita sala.js (alvos "*", "tv:", "pessoa:")
// e o alarme roda pelo proximoAlarme(), como o storage.setAlarm de la.
//
//   node tests/juntos_e2e.mjs <porta>      (tests/juntos_e2e.sh sobe tudo)
import net from "node:net";
import { SalaLogica } from "../servidor/juntos/src/logica.js";

const porta = Number(process.argv[2] || 7788);
const l = new SalaLogica({ max: 5 });
const conexoes = new Map();   // pessoa -> socket
let nonce = 0;
const SALA = "0123456789abcdef0123456789abcdef";
const BILHETE = {
  host: { pessoa: "nuvio:aaa:2", nome: "Marina", papel: "anfitriao",
    cfg: { ep: "tt7660850:3:4", titulo: "The Bear", poster: "", imp: { durMs: 2052000 }, controle: "todos", espera: 20, pos: 0, codigo: "R4K9TX" } },
  guest: { pessoa: "nuvio:aaa", nome: "Henrique", papel: "convidado" },
};

function entregar(out) {
  for (const e of out.envios || []) {
    const txt = JSON.stringify(e.msg) + "\n";
    const i = e.para.indexOf(":");
    const alvo = e.para === "*" ? [...conexoes.keys()] : [e.para.slice(i + 1)];
    for (const p of alvo) conexoes.get(p)?.write(txt);
  }
  for (const f of out.fechar || []) console.log("[sala] fechar", f.para, f.codigo, f.motivo);
  armar();
}
let timer = null;
function armar() {
  clearTimeout(timer);
  const t = l.proximoAlarme();
  if (t) timer = setTimeout(() => entregar(l.alarme()), Math.max(0, t - Date.now()) + 5);
}

net.createServer((sock) => {
  let buf = "", cx = null;
  sock.setEncoding("utf8");
  sock.on("data", (d) => {
    buf += d;
    let k;
    while ((k = buf.indexOf("\n")) >= 0) {
      const linha = buf.slice(0, k); buf = buf.slice(k + 1);
      if (!linha.trim()) continue;
      const m = JSON.parse(linha);
      if (!cx) {
        const b = { v: 1, sala: SALA, exp: Math.floor(Date.now() / 1000) + 60, n: "n" + ++nonce, ...BILHETE[m.papel] };
        const r = l.conectar(b);
        if (!r.ok) { console.log("[sala] recusado", r.codigo); sock.end(); return; }
        cx = r.cx;
        conexoes.set(cx.pessoa, sock);
        console.log("[sala] entrou", cx.pessoa);
        entregar(r);
        continue;
      }
      if (m.t !== "ping" && m.t !== "estado") console.log("[sala] <-", cx.pessoa, linha);
      entregar(l.mensagem(cx, m));
      if (m.t === "estado") {
        const r = l.s?.rel;
        if (r) process.stdout.write(`[sala] ${cx.pessoa} ${m.st} | sala ${r.estado} pos0=${r.pos0.toFixed(1)}\n`);
      }
    }
  });
  sock.on("close", () => { if (cx) { conexoes.delete(cx.pessoa); entregar(l.desconectar(cx)); } });
}).listen(porta, "0.0.0.0", () => console.log("[sala] ouvindo", porta));
