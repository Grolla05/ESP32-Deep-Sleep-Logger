/**
 * Receptor do Data Logger com Deep Sleep (Google Apps Script).
 *
 * 1. Crie uma planilha no Google Sheets > Extensões > Apps Script.
 * 2. Cole este arquivo, ajuste TOKEN (igual ao TOKEN_ENVIO do secrets.h).
 * 3. Implantar > Nova implantação > App da Web
 *      Executar como: você | Quem pode acessar: Qualquer pessoa
 * 4. Copie a URL /exec para URL_ENVIO no secrets.h.
 *
 * O ESP32 não sabe a hora real (não usa NTP para economizar energia). Cada
 * leitura traz "t" (relógio do dispositivo, em s) e o lote traz "agora_s"
 * (o mesmo relógio no momento do envio). A data real de cada leitura é:
 *     recebido_em - (agora_s - t)
 */
const TOKEN = 'troque-este-token';
const ABA = 'leituras';

function doPost(e) {
  let dados;
  try {
    dados = JSON.parse(e.postData.contents);
  } catch (err) {
    return resposta({ ok: false, erro: 'json invalido' });
  }
  if (TOKEN && dados.token !== TOKEN) return resposta({ ok: false, erro: 'token' });

  const planilha = SpreadsheetApp.getActiveSpreadsheet();
  const aba = planilha.getSheetByName(ABA) || planilha.insertSheet(ABA);
  if (aba.getLastRow() === 0) {
    aba.appendRow(['data_leitura', 'dispositivo', 'seq', 'ldr_mv', 'pot_mv',
                   'boot', 'descartadas', 'rssi', 'recebido_em']);
  }

  const recebido = new Date();
  const linhas = (dados.leituras || []).map(function (l) {
    const atrasoMs = (dados.agora_s - l.t) * 1000;
    return [new Date(recebido.getTime() - atrasoMs), dados.dispositivo, l.seq,
            l.ldr_mv, l.pot_mv, dados.boots, dados.descartadas, dados.rssi, recebido];
  });
  if (linhas.length) {
    aba.getRange(aba.getLastRow() + 1, 1, linhas.length, linhas[0].length).setValues(linhas);
  }
  return resposta({ ok: true, gravadas: linhas.length });
}

function resposta(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj))
    .setMimeType(ContentService.MimeType.JSON);
}
