// Roda o assistente/casa/Casa.gs no Node com imitações dos serviços do Google:
//   node assistente/testes/teste_casa_gs.js assistente/casa/Casa.gs
const fs = require('fs'), vm = require('vm');
const OFFSET = -3 * 3600000; // São Paulo
let AGORA = Date.UTC(2026, 11, 9, 18, 0, 0); // 15h00 em SP
const RealDate = Date;
class FakeDate extends RealDate { constructor(...a) { if (a.length === 0) super(AGORA); else super(...a); } static now() { return AGORA; } }
function fmt(d, tz, pat) {
  const t = new RealDate(d.getTime() + OFFSET);
  const v = { yyyy: t.getUTCFullYear(), MM: String(t.getUTCMonth() + 1).padStart(2, '0'), dd: String(t.getUTCDate()).padStart(2, '0'),
    HH: String(t.getUTCHours()).padStart(2, '0'), mm: String(t.getUTCMinutes()).padStart(2, '0'), ss: String(t.getUTCSeconds()).padStart(2, '0'),
    u: String(t.getUTCDay() === 0 ? 7 : t.getUTCDay()) };
  let out = '', i = 0;
  while (i < pat.length) {
    if (pat[i] === "'") { const j = pat.indexOf("'", i + 1); out += pat.slice(i + 1, j); i = j + 1; continue; }
    const tok = ['yyyy', 'MM', 'dd', 'HH', 'mm', 'ss', 'u'].find(k => pat.startsWith(k, i));
    if (tok) { out += v[tok]; i += tok.length; } else { out += pat[i++]; }
  }
  return out;
}
function parse(s, tz, pat) {
  const m = s.match(/^(\d{4})-(\d{2})-(\d{2}) (\d{2}):(\d{2})(?::(\d{2}))?$/);
  if (!m) throw new Error('parse ' + s);
  return new RealDate(Date.UTC(+m[1], m[2] - 1, +m[3], +m[4], +m[5], +(m[6] || 0)) - OFFSET);
}
class Range { constructor(sh, r, c, nr, nc) { Object.assign(this, { sh, r, c, nr, nc }); }
  getValues() { const o = []; for (let i = 0; i < this.nr; i++) { const row = []; for (let j = 0; j < this.nc; j++) row.push((this.sh.d[this.r - 1 + i] || [])[this.c - 1 + j] ?? ''); o.push(row); } return o; }
  setValues(v) { v.forEach((row, i) => { const R = this.sh.d[this.r - 1 + i] ||= []; row.forEach((x, j) => R[this.c - 1 + j] = x); }); return this; }
  setFontWeight() { return this; } }
class Sheet { constructor(n) { this.n = n; this.d = []; } setName(n) { this.n = n; return this; }
  getRange(r, c, nr = 1, nc = 1) { return new Range(this, r, c, nr, nc); } appendRow(r) { this.d.push(r); }
  getLastRow() { return this.d.length; } deleteRows(s, n) { this.d.splice(s - 1, n); } setFrozenRows() {} autoResizeColumns() {} }
const ss = { sh: [new Sheet('Sheet1')], getSheets() { return this.sh; }, insertSheet(n) { const s = new Sheet(n); this.sh.push(s); return s; },
  getSheetByName(n) { return this.sh.find(s => s.n === n); }, getUrl: () => 'https://planilha', getId: () => 'PLAN' };
let criadas = 0;
const props = {}; const emails = []; const arquivos = {};
const ctx = {
  Date: FakeDate, console, JSON, Math, Number, String, Object, isFinite, encodeURIComponent,
  SpreadsheetApp: { create() { criadas++; return ss; }, openById() { return ss; } },
  PropertiesService: { getScriptProperties: () => ({ getProperty: k => props[k] ?? null, setProperty: (k, v) => { props[k] = v; }, setProperties: o => Object.assign(props, o) }) },
  LockService: { getScriptLock: () => ({ waitLock() {}, tryLock: () => true, releaseLock() {} }) },
  Utilities: { formatDate: fmt, parseDate: parse, base64Decode: b => Buffer.from(b, 'base64'), base64Encode: b => Buffer.from(b).toString('base64'),
    newBlob: (b, t, n) => ({ b, t, n }), getUuid: () => 'abcdef1234' },
  DriveApp: { createFolder: () => ({ getId: () => 'PASTA', getUrl: () => 'https://pasta', getFiles: () => ({ hasNext: () => false }),
      createFile: blob => { const id = 'F' + Object.keys(arquivos).length; arquivos[id] = blob; return { getUrl: () => 'https://drive/' + id, getId: () => id, setDescription() {} }; } }),
    getFolderById() { return this.createFolder(); }, getFileById: id => ({ getBlob: () => ({ getBytes: () => arquivos[id].b }) }) },
  ContentService: { createTextOutput: t => ({ t, setMimeType() { return this; }, getContent() { return this.t; } }), MimeType: { JSON: 'json' } },
  HtmlService: { createHtmlOutput: h => ({ h, setTitle() { return this; }, getContent() { return this.h; } }) },
  MailApp: { sendEmail: o => emails.push(o) },
  ScriptApp: { getService: () => ({ getUrl: () => 'https://script/exec' }), getProjectTriggers: () => [], deleteTrigger() {},
    newTrigger: () => ({ timeBased() { return this; }, everyMinutes() { return this; }, create() {} }) },
};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync(process.argv[2], 'utf8'), ctx);
vm.runInContext("CONFIG.TOKEN='segredo-de-teste-123456'; CONFIG.EMAIL_DONO='dono@teste.com';", ctx);
const post = o => JSON.parse(ctx.doPost({ postData: { contents: JSON.stringify(Object.assign({ token: 'segredo-de-teste-123456' }, o)) } }).getContent());
let falhas = 0; const confere = (c, m) => { if (!c) { console.log('FALHOU: ' + m); falhas++; } };

ctx.instalar();
confere(post({ acao: 'pendentes', token: 'errado' }).ok === false, 'senha errada recusada');
let r = post({ acao: 'pendentes', versao: '42', mic_fundo: -62, mic_pico: -40, wifi_rssi: -55, radar_ok: true, presenca: false, alvos: 0, visto_min: 12, movimento_min: 15, pc_rede: 1 });
confere(r.ok && r.vigia.ativo && r.vigia.limiar === 18, 'pendentes responde vigia');
r = post({ acao: 'pc', host: 'CPU_JACK', ligado_min: 125, cpu: 12.4, memoria: 48, webcam: true });
confere(r.ok && r.foto === false, 'pc sem foto pedida');
AGORA += 60000;
ctx.doGet({ parameter: { chave: 'segredo-de-teste-123456', foto: '1' } });
r = post({ acao: 'pc', host: 'CPU_JACK', ligado_min: 126 });
confere(r.foto === true, 'pc recebe pedido de foto');
r = post({ acao: 'foto', imagem_b64: Buffer.from('jpegfalso').toString('base64') });
confere(r.ok, 'foto guardada');
confere(post({ acao: 'pc', ligado_min: 127 }).foto === false, 'pedido de foto zerado');
// modo ausente + chegada => e-mail
ctx.doGet({ parameter: { chave: 'segredo-de-teste-123456', ausente: 'sim' } });
r = post({ acao: 'presenca', estado: 'chegou', alvos: 1, mais_perto_cm: 230 });
confere(r.ok && emails.length === 1 && /Movimento em casa/.test(emails[0].subject), 'e-mail de chegada no modo ausente');
confere(post({ acao: 'pc' }).foto === true, 'chegada no modo ausente pede foto');
post({ acao: 'presenca', estado: 'chegou', alvos: 2 });
confere(emails.length === 1, 'segundo aviso segurado pelo intervalo');
post({ acao: 'barulho', pico: -30, fundo: -62, duracao_ms: 800 });
post({ acao: 'lembrete', descricao: 'dentista', daqui_minutos: 30 });
confere(/dentista/.test(post({ acao: 'agenda', dias: 1 }).texto), 'agenda');
const rel = vm.runInContext('relatorio_()', ctx);
console.log('---- relatório ----\n' + rel + '\n-------------------');
confere(/1 chegada\(s\)|2 chegada\(s\)/.test(rel) && /1 barulho/.test(rel), 'contagem de eventos');
confere(/PC: ligado \(ligado há 2 h 7 min, CPU 12%, memória 48%\)|PC: ligado/.test(rel), 'pc ligado');
confere(/Modo ausente: ligado/.test(rel), 'modo ausente no relatório');
// assistente some: e-mail de offline uma vez
AGORA += 40 * 60000;
ctx.manutencao(); ctx.manutencao();
confere(emails.filter(e => /sem sinal/.test(e.subject)).length === 1, 'alerta offline uma vez');
confere(/Assistente sem sinal/.test(vm.runInContext('relatorio_()', ctx)), 'relatório avisa sem sinal');
const painel = ctx.doGet({ parameter: { chave: 'segredo-de-teste-123456' } }).getContent();
confere(/data:image\/jpeg;base64,/.test(painel), 'painel mostra a foto');
confere(ctx.doGet({ parameter: { chave: 'x' } }).getContent() === 'OK', 'painel sem senha não mostra nada');
console.log('Estado:', ss.getSheetByName('Estado').d.slice(1, 8).map(r => r[0] + '=' + r[1]).join(' | '));
console.log(falhas ? falhas + ' falha(s)' : 'OK: todos os testes do Apps Script passaram');
process.exit(falhas ? 1 : 0);
