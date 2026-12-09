/**
 * =============================================================================
 *  Casa — vigia da casa (Google Apps Script, gratuito)
 * =============================================================================
 *  Recebe os dados de dois aparelhos e guarda tudo numa planilha do Google:
 *    - a assistente no perfil "casa" (ESP32): microfone, radar LD2450, PC na rede,
 *      e também agenda/lembretes/e-mail, como no Apps Script do consultório
 *    - o agente do PC (assistente/casa/pc_agente.py): PC ligado e fotos da webcam
 *
 *  Planilha "Casa — sensores" (criada pela função instalar):
 *    aba Estado  -> uma linha por informação, sempre o valor mais recente
 *    aba Eventos -> histórico: chegou alguém, ficou vazio, barulho, foto, PC...
 *  Pasta "Casa — fotos" no Drive: as fotos da webcam.
 *
 *  PEDIR UMA FOTO: escreva "sim" na célula B2 da aba Estado (linha foto_pedida),
 *  ou abra o painel com &foto=1. O agente do PC confere a cada 30 s, tira a foto,
 *  envia, e a célula volta para "não".
 *
 *  INSTALAÇÃO (uma vez, na sua conta Google):
 *    1. script.google.com > Novo projeto. Apague o conteúdo e cole este arquivo.
 *    2. Troque as linhas marcadas no CONFIG e salve (Ctrl+S).
 *    3. Selecione a função "instalar" e clique em Executar (autorize o acesso).
 *       Ela cria a planilha e a pasta e mostra o link delas no registro.
 *    4. Implantar > Nova implantação > Tipo "App da Web"
 *         Executar como: Eu  |  Quem pode acessar: Qualquer pessoa
 *       A URL que termina em /exec é o CASA_APPS_SCRIPT_URL (Secrets do GitHub)
 *       e o "url" do pc_agente.ini. O TOKEN abaixo é o CASA_APPS_SCRIPT_TOKEN.
 *
 *  PAINEL: abra no celular  <URL /exec>?chave=<TOKEN>
 *    Mostra a situação agora e a última foto. Com &foto=1 pede uma foto nova.
 *
 *  Privacidade: nenhum áudio é gravado ou enviado (só o volume do som). Fotos só
 *  quando alguém pede. Avise quem mora ou trabalha na casa que há câmera e sensores.
 * =============================================================================
 */

const CONFIG = {
  // ======== SÓ ESTAS LINHAS PRECISAM SER TROCADAS ========
  TOKEN: 'TROQUE-POR-UMA-SENHA-LONGA',   // senha dos aparelhos. Não compartilhe.
  EMAIL_DONO: 'seu-email@exemplo.com',   // avisos e e-mails pedidos à assistente
  // ========================================================

  NOME_ASSISTENTE: 'Assistente da casa',
  FUSO: 'America/Sao_Paulo',
  LIMITE_EMAILS_DIA: 30,
  COR: '#1f4e79',

  // Barulho: o aparelho mede o som o dia todo (sem gravar). Avisa por e-mail?
  VIGIA_LIMIAR: 'media',            // 'baixa', 'media' ou 'alta' (sensibilidade)
  EMAIL_BARULHO: false,             // true = manda e-mail a cada barulho (no máx. 1 a cada 15 min)
  // Presença: e-mail quando o radar vê alguém chegar com o modo "ausente" ligado
  // (célula B3 da aba Estado = "sim"; dá para ligar e desligar pelo painel).
  EMAIL_PRESENCA_AUSENTE: true,
  INTERVALO_EMAIL_MIN: 15,
  ALERTA_OFFLINE_MIN: 30,           // avisa se a assistente ficar tanto tempo sem sinal
  GUARDAR_EVENTOS_DIAS: 60,
  GUARDAR_FOTOS_DIAS: 30,
};

// Linhas fixas da aba Estado (a ordem não muda: quem lê a planilha conta com ela).
const ESTADO = [
  ['foto_pedida', 'não', 'escreva "sim" para pedir uma foto nova da webcam do PC'],
  ['modo_ausente', 'não', '"sim" = você está fora: chegada de alguém gera e-mail'],
  ['assistente_ultimo_sinal', '', 'último contato da assistente'],
  ['assistente_versao', '', 'versão do firmware'],
  ['presenca', '', 'radar: "alguém" ou "vazio"'],
  ['pessoas_agora', '', 'quantas pessoas o radar vê agora (até 3)'],
  ['ultima_pessoa_vista', '', 'quando o radar viu alguém pela última vez'],
  ['ultimo_movimento', '', 'quando alguém se mexeu pela última vez'],
  ['radar_ok', '', 'o radar está mandando dados?'],
  ['som_fundo_db', '', 'ruído de fundo (dB; mais perto de 0 = mais alto)'],
  ['som_pico_db', '', 'som mais alto nos últimos 2 minutos'],
  ['pc_rede', '', 'o PC responde na rede de casa (visto pela assistente)'],
  ['pc_agente_ultimo_sinal', '', 'último contato do agente do PC'],
  ['pc_info', '', 'dados do PC (tempo ligado, uso)'],
  ['foto_ultima_quando', '', 'quando foi tirada a última foto'],
  ['foto_ultima_link', '', 'link da última foto no Drive'],
  ['foto_ultima_id', '', 'id da última foto no Drive'],
  ['wifi_rssi', '', 'sinal do Wi-Fi da assistente (dBm)'],
];

const DIAS = ['domingo', 'segunda-feira', 'terça-feira', 'quarta-feira', 'quinta-feira', 'sexta-feira', 'sábado'];

// -----------------------------------------------------------------------------
//  Entrada dos aparelhos
// -----------------------------------------------------------------------------
function doPost(e) {
  let req;
  try {
    req = JSON.parse(e.postData.contents);
  } catch (err) {
    return json_({ ok: false, erro: 'Pedido inválido.' });
  }
  if (!req || req.token !== CONFIG.TOKEN) {
    return json_({ ok: false, erro: 'Senha do aparelho não confere com o servidor.' });
  }
  const lock = LockService.getScriptLock();
  lock.waitLock(25000);
  try {
    switch (req.acao) {
      // --- assistente (ESP32) ---
      case 'pendentes': return json_(acaoPendentes_(req));
      case 'presenca':  return json_(acaoPresenca_(req));
      case 'barulho':   return json_(acaoBarulho_(req));
      case 'agora':     return json_({ ok: true, texto: 'Agora é ' + dataPorExtenso_(new Date()) + ' (horário de Brasília).' });
      case 'email':     return json_(acaoEmail_(req));
      case 'lembrete':  return json_(acaoLembrete_(req));
      case 'agenda':    return json_(acaoAgenda_(req));
      case 'cancelar':  return json_(acaoCancelar_(req));
      // --- agente do PC ---
      case 'pc':        return json_(acaoPc_(req));
      case 'foto':      return json_(acaoFoto_(req));
      default:          return json_({ ok: false, erro: 'Ação desconhecida: ' + req.acao });
    }
  } catch (err) {
    console.error(err);
    return json_({ ok: false, erro: 'Erro no servidor: ' + err.message });
  } finally {
    lock.releaseLock();
  }
}

// Sinal de vida da assistente (a cada 2 min), com os sensores.
function acaoPendentes_(req) {
  const agora = new Date();
  const est = {
    assistente_ultimo_sinal: agora,
    assistente_versao: req.versao || '',
    som_fundo_db: num_(req.mic_fundo),
    som_pico_db: num_(req.mic_pico),
    wifi_rssi: num_(req.wifi_rssi),
  };
  if (typeof req.radar_ok === 'boolean') {
    est.radar_ok = req.radar_ok ? 'sim' : 'não';
    est.presenca = req.presenca ? 'alguém' : 'vazio';
    est.pessoas_agora = num_(req.alvos);
    if (req.visto_min >= 0) est.ultima_pessoa_vista = new Date(agora.getTime() - req.visto_min * 60000);
    if (req.movimento_min >= 0) est.ultimo_movimento = new Date(agora.getTime() - req.movimento_min * 60000);
    est.pc_rede = req.pc_rede === 1 ? 'responde (ligado)' : req.pc_rede === 0 ? 'não responde' : 'não testado';
  }
  gravarEstado_(est);
  props_().setProperty('alerta_offline', '');

  // Lembretes vencidos (o aparelho avisa com som e voz)
  const lista = lembretes_();
  const itens = [];
  let mudou = false;
  lista.forEach(l => {
    if (!l.aparelho && l.quando <= agora.getTime()) {
      if (l.quando > agora.getTime() - 2 * 3600000) itens.push(l.descricao);
      l.aparelho = true;
      mudou = true;
    }
  });
  if (mudou) salvarLembretes_(lista);

  // Na casa o microfone vigia o dia todo; o e-mail de barulho é opcional.
  const limiar = { baixa: 25, media: 18, alta: 12 }[CONFIG.VIGIA_LIMIAR] || 18;
  return { ok: true, itens: itens, vigia: { ativo: true, limiar: limiar } };
}

function acaoPresenca_(req) {
  const chegou = req.estado === 'chegou';
  const detalhe = chegou
    ? (num_(req.alvos) || 1) + ' pessoa(s), a mais próxima a ' + num_(req.mais_perto_cm) + ' cm'
    : 'ninguém no alcance do radar há 30 s';
  evento_(chegou ? 'chegou alguém' : 'ficou vazio', detalhe);
  gravarEstado_({ presenca: chegou ? 'alguém' : 'vazio', pessoas_agora: chegou ? (num_(req.alvos) || 1) : 0 });
  if (chegou && CONFIG.EMAIL_PRESENCA_AUSENTE && sim_(lerEstado_().modo_ausente)) {
    if (podeAvisar_('presenca')) {
      pedirFoto_();  // a foto chega em ~1 min e aparece no painel
      enviarEmail_('🚶 Movimento em casa — ' + horaMinuto_(new Date()),
        'O radar viu alguém chegar em casa ' + quandoFalado_(new Date()) + ' (' + detalhe + ').\n\n' +
        'O modo ausente está ligado. Pedi uma foto da webcam do PC; ela aparece no painel em cerca de 1 minuto.\n\n' +
        'Painel: ' + urlPainel_(), true);
    }
  }
  return { ok: true, texto: 'Registrado.' };
}

function acaoBarulho_(req) {
  const acima = Math.max(0, Math.round(num_(req.pico) - num_(req.fundo)));
  const intensidade = acima >= 35 ? 'muito forte' : acima >= 25 ? 'forte' : 'moderado';
  evento_('barulho', intensidade + ' (' + acima + ' dB acima do fundo, ' + num_(req.duracao_ms) + ' ms)');
  if (CONFIG.EMAIL_BARULHO && podeAvisar_('barulho')) {
    enviarEmail_('🔊 Barulho em casa — ' + horaMinuto_(new Date()),
      'A assistente ouviu um barulho ' + intensidade + ' ' + quandoFalado_(new Date()) + '.\n' +
      'Nenhum áudio é gravado: ela só mede o volume.\n\nPainel: ' + urlPainel_(), true);
  }
  return { ok: true, texto: 'Barulho registrado.' };
}

// Sinal de vida do agente do PC (a cada 30 s). Responde se há foto pedida.
function acaoPc_(req) {
  const est = lerEstado_();
  const antes = ms_(est.pc_agente_ultimo_sinal);
  if (!antes || Date.now() - antes > 5 * 60000) evento_('PC ligado', String(req.host || ''));
  const info = [];
  if (req.ligado_min >= 0) info.push('ligado há ' + duracao_(req.ligado_min));
  if (typeof req.cpu === 'number') info.push('CPU ' + Math.round(req.cpu) + '%');
  if (typeof req.memoria === 'number') info.push('memória ' + Math.round(req.memoria) + '%');
  if (req.webcam === false) info.push('webcam não encontrada');
  const mudancas = { pc_agente_ultimo_sinal: new Date() };
  if (info.length) mudancas.pc_info = info.join(', ');
  gravarEstado_(mudancas);
  return { ok: true, foto: sim_(est.foto_pedida) };
}

function acaoFoto_(req) {
  const b64 = String(req.imagem_b64 || '');
  if (!b64) {
    gravarEstado_({ foto_pedida: 'não' });
    evento_('foto falhou', String(req.erro || 'sem imagem'));
    return { ok: true, texto: 'Pedido de foto encerrado sem imagem.' };
  }
  const agora = new Date();
  const nome = 'casa_' + Utilities.formatDate(agora, CONFIG.FUSO, 'yyyy-MM-dd_HH-mm-ss') + '.jpg';
  const blob = Utilities.newBlob(Utilities.base64Decode(b64), 'image/jpeg', nome);
  const arquivo = pasta_().createFile(blob);
  arquivo.setDescription('Webcam do PC — ' + dataPorExtenso_(agora));
  gravarEstado_({
    foto_pedida: 'não', foto_ultima_quando: agora,
    foto_ultima_link: arquivo.getUrl(), foto_ultima_id: arquivo.getId(),
  });
  evento_('foto', arquivo.getUrl());
  return { ok: true, texto: 'Foto guardada.' };
}

// -----------------------------------------------------------------------------
//  Painel no celular:  <URL>/exec?chave=TOKEN   (&foto=1 pede uma foto nova,
//  &ausente=sim / &ausente=nao liga e desliga o modo ausente)
// -----------------------------------------------------------------------------
function doGet(e) {
  const p = (e && e.parameter) || {};
  if (p.chave !== CONFIG.TOKEN) return ContentService.createTextOutput('OK');
  if (p.foto === '1') pedirFoto_();
  if (p.ausente === 'sim' || p.ausente === 'nao') gravarEstado_({ modo_ausente: p.ausente === 'sim' ? 'sim' : 'não' });

  const est = lerEstado_();
  let foto = '';
  if (est.foto_ultima_id) {
    try {
      const blob = DriveApp.getFileById(est.foto_ultima_id).getBlob();
      foto = `<img alt="Última foto" style="width:100%;border-radius:10px;margin-top:8px"
              src="data:image/jpeg;base64,${Utilities.base64Encode(blob.getBytes())}">
              <p style="color:#666;font-size:13px">Foto de ${esc_(quandoCurto_(lerQuando_(est.foto_ultima_quando)))}</p>`;
    } catch (err) { foto = '<p>Não consegui abrir a última foto.</p>'; }
  }
  const base = urlPainel_();
  const html = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
    <title>${esc_(CONFIG.NOME_ASSISTENTE)}</title>
    <body style="font-family:system-ui,sans-serif;max-width:560px;margin:20px auto;padding:0 16px;color:#222">
    <h2 style="margin-bottom:4px">🏠 Casa agora</h2>
    <pre style="white-space:pre-wrap;font:16px/1.5 system-ui,sans-serif">${esc_(relatorio_())}</pre>
    <p>${sim_(est.foto_pedida) ? '📷 Foto pedida: atualize a página em 1 minuto.' :
        `<a href="${base}&foto=1">📷 Tirar foto agora</a>`} ·
      ${sim_(est.modo_ausente) ? `<a href="${base}&ausente=nao">🔓 Desligar modo ausente</a>` :
        `<a href="${base}&ausente=sim">🔒 Ligar modo ausente</a>`}</p>
    ${foto}
    <p style="color:#888;font-size:13px">Nenhum áudio é gravado: só o volume do som. Fotos só quando alguém pede.</p>
    </body>`;
  return HtmlService.createHtmlOutput(html).setTitle(CONFIG.NOME_ASSISTENTE);
}

// Texto do relatório (painel e e-mail). Também é o que o Claude lê na planilha.
function relatorio_() {
  const est = lerEstado_();
  const agora = Date.now();
  const linhas = [];
  linhas.push('Relatório de ' + dataPorExtenso_(new Date()));

  const sinal = ms_(est.assistente_ultimo_sinal);
  if (!sinal || agora - sinal > 10 * 60000) {
    linhas.push('⚠️ Assistente sem sinal' + (sinal ? ' desde ' + quandoCurto_(new Date(sinal)) : '') +
      ' (sem energia ou sem Wi-Fi?). Os dados abaixo podem estar velhos.');
  }
  if (est.radar_ok === 'não') linhas.push('⚠️ O radar de presença não está mandando dados.');
  if (est.presenca === 'alguém') {
    linhas.push('👤 Presença: ' + (est.pessoas_agora || 1) + ' pessoa(s) no ambiente agora.');
  } else if (est.presenca === 'vazio') {
    linhas.push('👤 Presença: ninguém agora' +
      (est.ultima_pessoa_vista ? '; última pessoa vista ' + quandoCurto_(lerQuando_(est.ultima_pessoa_vista)) : '') + '.');
  }
  if (est.ultimo_movimento) linhas.push('🚶 Último movimento: ' + quandoCurto_(lerQuando_(est.ultimo_movimento)) + '.');

  const eventos = eventosDesde_(agora - 12 * 3600000);
  const chegadas = eventos.filter(e => e.tipo === 'chegou alguém');
  const barulhos = eventos.filter(e => e.tipo === 'barulho');
  linhas.push('📋 Últimas 12 h: ' + chegadas.length + ' chegada(s) de alguém, ' + barulhos.length + ' barulho(s).');
  if (barulhos.length) linhas.push('   Último barulho: ' + quandoCurto_(barulhos[barulhos.length - 1].quando) + ', ' + barulhos[barulhos.length - 1].detalhe + '.');
  if (est.som_fundo_db !== '') linhas.push('🔈 Som de fundo: ' + est.som_fundo_db + ' dB (pico recente ' + est.som_pico_db + ' dB).');

  const pcAgente = ms_(est.pc_agente_ultimo_sinal);
  if (pcAgente && agora - pcAgente < 3 * 60000) {
    linhas.push('🖥️ PC: ligado' + (est.pc_info ? ' (' + est.pc_info + ')' : '') + '.');
  } else if (String(est.pc_rede).indexOf('responde (') === 0) {
    linhas.push('🖥️ PC: responde na rede, mas o agente da webcam não está rodando.');
  } else {
    linhas.push('🖥️ PC: desligado ou fora da rede' + (pcAgente ? ' (último sinal ' + quandoCurto_(new Date(pcAgente)) + ')' : '') + '.');
  }
  if (est.foto_ultima_quando) linhas.push('📷 Última foto: ' + quandoCurto_(lerQuando_(est.foto_ultima_quando)) + '.');
  linhas.push('🔒 Modo ausente: ' + (sim_(est.modo_ausente) ? 'ligado' : 'desligado') + '.');
  return linhas.join('\n');
}

// -----------------------------------------------------------------------------
//  Rotina automática (a cada 5 min): avisa se a assistente sumir e faz limpeza
// -----------------------------------------------------------------------------
function manutencao() {
  const lock = LockService.getScriptLock();
  if (!lock.tryLock(20000)) return;
  try {
    const est = lerEstado_();
    const sinal = ms_(est.assistente_ultimo_sinal);
    if (sinal && Date.now() - sinal > CONFIG.ALERTA_OFFLINE_MIN * 60000 && !props_().getProperty('alerta_offline')) {
      props_().setProperty('alerta_offline', '1');
      evento_('assistente sem sinal', 'desde ' + quandoCurto_(new Date(sinal)));
      enviarEmail_('⚠️ Casa: assistente sem sinal',
        'A assistente de casa não dá sinal desde ' + dataPorExtenso_(new Date(sinal)) + '.\n' +
        'Pode ser falta de energia, Wi-Fi fora do ar ou o aparelho desligado.', true);
    }
    // Lembretes por e-mail na hora certa
    const lista = lembretes_();
    lista.forEach(l => {
      if (!l.email && l.quando <= Date.now()) {
        if (enviarEmail_('🔔 Lembrete: ' + l.descricao, 'Lembrete de ' + quandoFalado_(new Date(l.quando)) + ':\n\n' + l.descricao, true).ok) l.email = true;
      }
    });
    salvarLembretes_(lista.filter(l => !(l.email && l.aparelho && l.quando < Date.now() - 7 * 86400000)));
    limpar_();
  } finally {
    lock.releaseLock();
  }
}

function limpar_() {
  const aba = planilha_().getSheetByName('Eventos');
  const limite = Date.now() - CONFIG.GUARDAR_EVENTOS_DIAS * 86400000;
  const n = aba.getLastRow() - 1;
  if (n > 0) {
    const datas = aba.getRange(2, 1, n, 1).getValues();
    let velhos = 0;
    while (velhos < n && new Date(datas[velhos][0]).getTime() < limite) velhos++;
    if (velhos > 0) aba.deleteRows(2, velhos);
  }
  const limiteFoto = Date.now() - CONFIG.GUARDAR_FOTOS_DIAS * 86400000;
  const fotos = pasta_().getFiles();
  while (fotos.hasNext()) {
    const f = fotos.next();
    if (f.getDateCreated().getTime() < limiteFoto) f.setTrashed(true);
  }
}

// -----------------------------------------------------------------------------
//  Instalação e testes (rode pelo editor)
// -----------------------------------------------------------------------------
function instalar() {
  if (CONFIG.TOKEN.indexOf('TROQUE') === 0 || CONFIG.TOKEN.length < 16) {
    throw new Error('Troque o TOKEN no CONFIG por uma senha longa (16+ letras e números) e salve.');
  }
  if (!/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(CONFIG.EMAIL_DONO) || CONFIG.EMAIL_DONO.indexOf('exemplo.com') > 0) {
    throw new Error('Troque EMAIL_DONO no CONFIG pelo seu e-mail e salve.');
  }
  const ss = planilha_();
  pasta_();
  ScriptApp.getProjectTriggers().forEach(t => {
    if (t.getHandlerFunction() === 'manutencao') ScriptApp.deleteTrigger(t);
  });
  ScriptApp.newTrigger('manutencao').timeBased().everyMinutes(5).create();
  console.log('PRONTO! Planilha: ' + ss.getUrl() + '\nFotos: ' + pasta_().getUrl() +
    '\nAgora: Implantar > Nova implantação > App da Web (Executar como: Eu; Acesso: Qualquer pessoa).');
}

function testarRelatorio() {
  console.log(relatorio_());
}

function testarPedidoDoAparelho() {
  const simulado = { postData: { contents: JSON.stringify({
    token: CONFIG.TOKEN, acao: 'pendentes', versao: 'teste', mic_fundo: -62, mic_pico: -40, wifi_rssi: -55,
    radar_ok: true, presenca: false, alvos: 0, visto_min: 12, movimento_min: 15, pc_rede: 1 }) } };
  console.log(doPost(simulado).getContent());
  console.log(relatorio_());
}

// -----------------------------------------------------------------------------
//  Agenda, lembretes e e-mail (os mesmos pedidos da assistente do consultório)
// -----------------------------------------------------------------------------
function acaoEmail_(req) {
  const assunto = String(req.assunto || '').trim() || 'Mensagem de ' + CONFIG.NOME_ASSISTENTE;
  const conteudo = String(req.conteudo || '').trim();
  if (!conteudo) return { ok: false, erro: 'O conteúdo do e-mail veio vazio.' };
  const r = enviarEmail_(assunto, conteudo, false);
  return r.ok ? { ok: true, texto: 'E-mail "' + assunto + '" enviado.' } : r;
}

function acaoLembrete_(req) {
  const descricao = String(req.descricao || '').trim();
  if (!descricao) return { ok: false, erro: 'Falta dizer do que é o lembrete.' };
  let quando;
  const minutos = Number(req.daqui_minutos || 0);
  if (minutos > 0) quando = new Date(Date.now() + minutos * 60000);
  else {
    quando = lerDataHora_(String(req.data_hora || ''));
    if (!quando) return { ok: false, erro: 'Não entendi a data/hora. Use AAAA-MM-DD HH:MM ou daqui_minutos. Hoje é ' + dataPorExtenso_(new Date()) + '.' };
  }
  if (quando.getTime() < Date.now() - 60000) return { ok: false, erro: 'Esse horário já passou. Agora é ' + dataPorExtenso_(new Date()) + '.' };
  const lista = lembretes_();
  lista.push({ id: Utilities.getUuid().slice(0, 8), descricao: descricao, quando: quando.getTime(), email: false, aparelho: false });
  salvarLembretes_(lista);
  return { ok: true, texto: 'Lembrete marcado para ' + quandoFalado_(quando) + ': ' + descricao + '.' };
}

function acaoAgenda_(req) {
  const dias = Math.min(Math.max(Number(req.dias || 7), 1), 60);
  const agora = Date.now();
  const itens = lembretes_().filter(l => l.quando > agora && l.quando <= agora + dias * 86400000).sort((a, b) => a.quando - b.quando);
  if (!itens.length) return { ok: true, texto: 'Não há nada marcado nos próximos ' + dias + ' dias.' };
  return { ok: true, texto: itens.length + ' compromisso(s) nos próximos ' + dias + ' dias. ' +
    itens.slice(0, 12).map(l => quandoFalado_(new Date(l.quando)) + ': ' + l.descricao).join('; ') + '.' };
}

function acaoCancelar_(req) {
  const trecho = normalizar_(req.trecho);
  if (!trecho) return { ok: false, erro: 'Diga um trecho do lembrete que quer cancelar.' };
  const lista = lembretes_();
  const alvo = lista.filter(l => l.quando > Date.now() && normalizar_(l.descricao).indexOf(trecho) >= 0).sort((a, b) => a.quando - b.quando)[0];
  if (!alvo) return { ok: true, texto: 'Não encontrei nenhum lembrete futuro com "' + req.trecho + '".' };
  salvarLembretes_(lista.filter(l => l.id !== alvo.id));
  return { ok: true, texto: 'Cancelei o lembrete de ' + quandoFalado_(new Date(alvo.quando)) + ': ' + alvo.descricao + '.' };
}

function enviarEmail_(assunto, conteudo, automatico) {
  const p = props_();
  const hoje = Utilities.formatDate(new Date(), CONFIG.FUSO, 'yyyy-MM-dd');
  let cont = p.getProperty('emails_dia') === hoje ? Number(p.getProperty('emails_qtd') || 0) : 0;
  if (cont >= CONFIG.LIMITE_EMAILS_DIA) return { ok: false, erro: 'Limite diário de e-mails atingido.' };
  MailApp.sendEmail({
    to: CONFIG.EMAIL_DONO, subject: assunto, name: CONFIG.NOME_ASSISTENTE,
    body: conteudo + '\n\n— ' + CONFIG.NOME_ASSISTENTE + (automatico ? ' (aviso automático)' : ''),
  });
  p.setProperties({ emails_dia: hoje, emails_qtd: String(cont + 1) });
  return { ok: true };
}

// No máximo um e-mail do mesmo tipo a cada INTERVALO_EMAIL_MIN.
function podeAvisar_(tipo) {
  const chave = 'ultimo_aviso_' + tipo;
  const ultimo = Number(props_().getProperty(chave) || 0);
  if (Date.now() - ultimo < CONFIG.INTERVALO_EMAIL_MIN * 60000) return false;
  props_().setProperty(chave, String(Date.now()));
  return true;
}

// -----------------------------------------------------------------------------
//  Planilha, pasta e armazenamento
// -----------------------------------------------------------------------------
function props_() { return PropertiesService.getScriptProperties(); }

function planilha_() {
  const id = props_().getProperty('planilha_id');
  if (id) {
    try { return SpreadsheetApp.openById(id); } catch (err) { /* apagada: cria outra */ }
  }
  const ss = SpreadsheetApp.create('Casa — sensores');
  const estado = ss.getSheets()[0].setName('Estado');
  estado.getRange(1, 1, 1, 4).setValues([['chave', 'valor', 'atualizado', 'o que é']]).setFontWeight('bold');
  estado.getRange(2, 1, ESTADO.length, 4).setValues(ESTADO.map(l => [l[0], l[1], '', l[2]]));
  estado.setFrozenRows(1);
  estado.autoResizeColumns(1, 4);
  const eventos = ss.insertSheet('Eventos');
  eventos.getRange(1, 1, 1, 3).setValues([['quando', 'tipo', 'detalhe']]).setFontWeight('bold');
  eventos.setFrozenRows(1);
  props_().setProperty('planilha_id', ss.getId());
  return ss;
}

function pasta_() {
  const id = props_().getProperty('pasta_id');
  if (id) {
    try { return DriveApp.getFolderById(id); } catch (err) { /* apagada: cria outra */ }
  }
  const pasta = DriveApp.createFolder('Casa — fotos');
  props_().setProperty('pasta_id', pasta.getId());
  return pasta;
}

function lerEstado_() {
  const valores = planilha_().getSheetByName('Estado').getRange(2, 1, ESTADO.length, 2).getValues();
  const est = {};
  valores.forEach(([k, v]) => { est[k] = v; });
  return est;
}

function gravarEstado_(mudancas) {
  const aba = planilha_().getSheetByName('Estado');
  const faixa = aba.getRange(2, 2, ESTADO.length, 2);
  const valores = faixa.getValues();
  const agora = quandoCurto_(new Date());
  ESTADO.forEach(([chave], i) => {
    if (Object.prototype.hasOwnProperty.call(mudancas, chave)) {
      let v = mudancas[chave];
      if (v instanceof Date) v = Utilities.formatDate(v, CONFIG.FUSO, 'yyyy-MM-dd HH:mm:ss');
      valores[i] = [v, agora];
    }
  });
  faixa.setValues(valores);
}

function pedirFoto_() { gravarEstado_({ foto_pedida: 'sim' }); }

function evento_(tipo, detalhe) {
  planilha_().getSheetByName('Eventos').appendRow([
    Utilities.formatDate(new Date(), CONFIG.FUSO, 'yyyy-MM-dd HH:mm:ss'), tipo, detalhe || '']);
}

function eventosDesde_(desde) {
  const aba = planilha_().getSheetByName('Eventos');
  const n = aba.getLastRow() - 1;
  if (n <= 0) return [];
  const ini = Math.max(2, aba.getLastRow() - 499);
  return aba.getRange(ini, 1, aba.getLastRow() - ini + 1, 3).getValues()
    .map(([q, t, d]) => ({ quando: lerQuando_(q), tipo: t, detalhe: d }))
    .filter(e => e.quando && e.quando.getTime() >= desde);
}

function lembretes_() { return JSON.parse(props_().getProperty('lembretes') || '[]'); }
function salvarLembretes_(lista) { props_().setProperty('lembretes', JSON.stringify(lista)); }

function urlPainel_() {
  return ScriptApp.getService().getUrl() + '?chave=' + encodeURIComponent(CONFIG.TOKEN);
}

// -----------------------------------------------------------------------------
//  Datas e utilidades
// -----------------------------------------------------------------------------
function ms_(v) { const d = lerQuando_(v); return d ? d.getTime() : 0; }

function lerQuando_(v) {
  if (v instanceof Date) return v;
  if (!v) return null;
  const t = String(v).replace('T', ' ');
  try { return Utilities.parseDate(t.slice(0, 19), CONFIG.FUSO, 'yyyy-MM-dd HH:mm:ss'); } catch (err) { return null; }
}

function lerDataHora_(texto) {
  let t = texto.trim().replace('T', ' ');
  if (!/^\d{4}-\d{2}-\d{2} \d{1,2}:\d{2}/.test(t)) return null;
  t = t.replace(/^(\d{4}-\d{2}-\d{2}) (\d):/, '$1 0$2:').slice(0, 16);
  return Utilities.parseDate(t, CONFIG.FUSO, 'yyyy-MM-dd HH:mm');
}

function horaMinuto_(d) { return Utilities.formatDate(d, CONFIG.FUSO, "HH'h'mm"); }
function quandoCurto_(d) { return d ? Utilities.formatDate(d, CONFIG.FUSO, "dd/MM 'às' HH'h'mm") : '?'; }
function dataPorExtenso_(d) {
  return DIAS[Number(Utilities.formatDate(d, CONFIG.FUSO, 'u')) % 7] + ', ' +
    Utilities.formatDate(d, CONFIG.FUSO, "dd/MM/yyyy, HH'h'mm");
}
function quandoFalado_(d) {
  const ymd = x => Utilities.formatDate(x, CONFIG.FUSO, 'yyyy-MM-dd');
  if (ymd(d) === ymd(new Date())) return 'hoje às ' + horaMinuto_(d);
  if (ymd(d) === ymd(new Date(Date.now() + 86400000))) return 'amanhã às ' + horaMinuto_(d);
  return dataPorExtenso_(d);
}
function duracao_(min) {
  min = Math.round(Number(min) || 0);
  if (min < 60) return min + ' min';
  if (min < 1440) return Math.floor(min / 60) + ' h ' + (min % 60) + ' min';
  return Math.floor(min / 1440) + ' dia(s) e ' + Math.floor((min % 1440) / 60) + ' h';
}
function num_(v) { const n = Number(v); return isFinite(n) ? n : 0; }
function sim_(v) { return normalizar_(v) === 'sim'; }
function json_(obj) { return ContentService.createTextOutput(JSON.stringify(obj)).setMimeType(ContentService.MimeType.JSON); }
function esc_(s) { return String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;'); }
function normalizar_(s) { return String(s || '').normalize('NFD').replace(/[̀-ͯ]/g, '').toLowerCase().trim(); }
