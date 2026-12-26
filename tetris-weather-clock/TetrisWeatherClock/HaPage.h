// Copyright (c) 2026 BancoLab. Licenza PolyForm Noncommercial 1.0.0 (file LICENSE); uso commerciale: vedi COMMERCIAL.md
// Pagina /ha: limiti del contatore e configurazione guidata per Home Assistant (genera il file YAML da copiare)
#pragma once
static const char HA_PAGE[] PROGMEM = R"HAHTML(<!doctype html><html lang="it"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Home Assistant - Tetris Weather Clock</title>
<style>body{font-family:system-ui,sans-serif;background:#10131a;color:#e6e9ef;margin:0;padding:16px;max-width:760px;margin:auto}
h1{font-size:20px}h2{font-size:16px;margin-top:26px}label{display:block;margin:10px 0 4px;font-size:13px;color:#9aa3b5}
input{width:100%;box-sizing:border-box;padding:9px;border-radius:8px;border:1px solid #2b3345;background:#171c27;color:#fff;font-size:15px}
button{margin-top:12px;padding:10px 16px;border:0;border-radius:8px;background:#3b82f6;color:#fff;font-size:15px}
pre{background:#0b0e14;border:1px solid #2b3345;border-radius:8px;padding:12px;overflow:auto;font-size:12px;max-height:420px}
.s{font-size:13px;color:#9aa3b5}.ok{color:#3ddc84}a{color:#7cb2ff}</style></head><body>
<h1>Home Assistant</h1>
<p class="s">Qui imposti i limiti del contatore e ottieni il file da copiare in Home Assistant per avere consumi sul pannello e comandi (luce, stile, messaggio). <a href="/">Torna alle impostazioni</a></p>
<div id="st" class="s">Stato: ...</div>
<h2>1. Limiti del contatore</h2>
<label>Limite di giorno (kW)</label><input id="ld" type="number" step="0.1" value="3.3">
<label>Limite 23:30-07:00, domenica e festivi (kW)</label><input id="ln" type="number" step="0.1" value="6">
<label>Secondi della pagina consumi (3-120)</label><input id="sn" type="number" step="1" min="3" max="120" value="8">
<label>Secondi con consumi oltre l'85% del limite (3-120)</label><input id="sa" type="number" step="1" min="3" max="120" value="20">
<button onclick="saveLim()">Salva limiti e tempi</button> <span id="ok" class="ok"></span>
<h2>2. Alexa</h2>
<p class="s">La scheda si presenta ad Alexa come due lampade (non servono abbonamenti). Dopo aver scelto i nomi, di' <b>"Alexa, cerca dispositivi"</b> (o dall'app Alexa: Dispositivi, Aggiungi, Luce, Philips Hue). Poi: "Alexa, accendi <i>nome</i>", "imposta <i>nome</i> al 50%". La luminosit&agrave; dello <b>stile</b> sceglie lo stile dell'orologio (0% = Tetris, 100% = ultimo). Se cambi i nomi, cerca di nuovo i dispositivi.</p>
<label>Nome del pannello</label><input id="n1" value="Orologio Tetris">
<label>Nome dello stile</label><input id="n2" value="Stile Tetris">
<button onclick="saveAx()">Salva nomi</button> <span id="axok" class="ok"></span>
<h2>3. I tuoi sensori in Home Assistant</h2>
<label>Sensore della potenza istantanea (W)</label><input id="ep" value="sensor.shelly_potenza">
<label>Sensore dell'energia di oggi (kWh)</label><input id="ek" value="sensor.shelly_energia_oggi">
<button onclick="gen()">Genera configurazione</button>
<h2>4. Cosa fare in Home Assistant</h2>
<p class="s">Copia il testo qui sotto in <b>/config/packages/tetrisclock.yaml</b> (se non hai la cartella <i>packages</i>, aggiungi sotto <i>homeassistant:</i> in configuration.yaml la riga <b>packages: !include_dir_named packages</b>), poi riavvia Home Assistant. Compaiono luce, stile, messaggio, pulsante di riavvio e l'invio automatico dei consumi.</p>
<button onclick="cp()">Copia</button> <span id="cpok" class="ok"></span>
<pre id="y">Premi "Genera configurazione".</pre>
<script>
var H=location.host;
function $(i){return document.getElementById(i)}
fetch('/api/ha/limits').then(function(r){return r.json()}).then(function(d){$('ld').value=d.day;$('sn').value=d.sec;$('sa').value=d.seca;$('ln').value=d.night});
function stato(){fetch('/api/ha/state').then(function(r){return r.json()}).then(function(d){
$('st').innerHTML='Stato: pannello '+'attivo - luce '+(d.on?'accesa':'spenta')+' - consumi da Home Assistant: '+(d.fresh?'<span class="ok">arrivano</span> ('+d.w+' W, limite '+d.limit+' kW)':'non ancora ricevuti')+' - versione '+d.fw;}).catch(function(){})}
stato();setInterval(stato,5000);
fetch('/api/ha/alexa').then(function(r){return r.json()}).then(function(d){$('n1').value=d.n1;$('n2').value=d.n2});
function saveAx(){fetch('/api/ha/alexa?n1='+encodeURIComponent($('n1').value)+'&n2='+encodeURIComponent($('n2').value),{method:'POST'}).then(function(){$('axok').textContent='Salvato: ora cerca di nuovo i dispositivi con Alexa';setTimeout(function(){$('axok').textContent=''},5000)})}
function saveLim(){fetch('/api/ha/limits?day='+$('ld').value+'&night='+$('ln').value+'&sec='+$('sn').value+'&seca='+$('sa').value,{method:'POST'}).then(function(){$('ok').textContent='Salvato';setTimeout(function(){$('ok').textContent=''},2500)})}
function gen(){
var u='http://'+H+'/api/';
var a=[
'rest_command:',
'  tetrisclock_power:',
'    url: "'+u+'ha/power?w={{ w }}&kwh={{ kwh }}"',
'    method: post',
'    timeout: 5',
'  tetrisclock_on:',
'    url: "'+u+'ha/cmd?on=1{% if br is defined %}&br={{ br }}{% endif %}"',
'    method: post',
'    timeout: 5',
'  tetrisclock_off:',
'    url: "'+u+'ha/cmd?on=0"',
'    method: post',
'    timeout: 5',
'  tetrisclock_style:',
'    url: "'+u+'ha/cmd?style={{ style }}"',
'    method: post',
'    timeout: 5',
'  tetrisclock_msg:',
'    url: "'+u+'ha/cmd?msg={{ msg | urlencode }}"',
'    method: post',
'    timeout: 5',
'  tetrisclock_reboot:',
'    url: "'+u+'reboot"',
'    method: post',
'    timeout: 5',
'',
'sensor:',
'  - platform: rest',
'    name: tetrisclock_stato',
'    unique_id: tetrisclock_stato',
'    resource: http://'+H+'/api/ha/state',
'    scan_interval: 15',
'    timeout: 5',
'    value_template: "{{ value_json.fw }}"',
'    json_attributes: ["on", br, style, w, kwh, limit, fresh, ram]',
'',
'input_text:',
'  tetrisclock_messaggio:',
'    name: "Tetris Clock messaggio"',
'    max: 150',
'',
'template:',
'  - light:',
'      - name: "Pannello Tetris Clock"',
'        unique_id: tetrisclock_pannello',
'        state: "{{ state_attr(\'sensor.tetrisclock_stato\', \'on\') == true }}"',
'        level: "{{ state_attr(\'sensor.tetrisclock_stato\', \'br\') | int(150) }}"',
'        turn_on:',
'          - action: rest_command.tetrisclock_on',
'            data:',
'              br: "{{ brightness | default(state_attr(\'sensor.tetrisclock_stato\', \'br\') | int(150)) }}"',
'        turn_off:',
'          - action: rest_command.tetrisclock_off',
'        set_level:',
'          - action: rest_command.tetrisclock_on',
'            data:',
'              br: "{{ brightness }}"',
'  - number:',
'      - name: "Tetris Clock stile orologio"',
'        unique_id: tetrisclock_stile',
'        min: 0',
'        max: 8',
'        step: 1',
'        state: "{{ state_attr(\'sensor.tetrisclock_stato\', \'style\') | int(0) }}"',
'        set_value:',
'          - action: rest_command.tetrisclock_style',
'            data:',
'              style: "{{ value | int }}"',
'  - button:',
'      - name: "Tetris Clock riavvia"',
'        unique_id: tetrisclock_riavvia',
'        press:',
'          - action: rest_command.tetrisclock_reboot',
'',
'automation:',
'  - alias: "Tetris Clock: consumi sul pannello"',
'    id: tetrisclock_consumi',
'    mode: single',
'    max_exceeded: silent',
'    trigger:',
'      - platform: time_pattern',
'        seconds: "/10"',
'    condition:',
'      - condition: template',
'        value_template: "{{ states(\''+$('ep').value+'\') not in [\'unknown\', \'unavailable\'] }}"',
'    action:',
'      - action: rest_command.tetrisclock_power',
'        data:',
'          w: "{{ states(\''+$('ep').value+'\') | float(0) | round(0) }}"',
'          kwh: "{{ states(\''+$('ek').value+'\') | float(0) | round(2) }}"',
'  - alias: "Tetris Clock: messaggio sul pannello"',
'    id: tetrisclock_messaggio',
'    mode: queued',
'    trigger:',
'      - platform: state',
'        entity_id: input_text.tetrisclock_messaggio',
'    condition:',
'      - condition: template',
'        value_template: "{{ trigger.to_state.state | trim not in [\'\', \'unknown\'] }}"',
'    action:',
'      - action: rest_command.tetrisclock_msg',
'        data:',
'          msg: "{{ trigger.to_state.state }}"'
];
$('y').textContent=a.join('\n');
}
function cp(){var t=$('y').textContent;if(navigator.clipboard){navigator.clipboard.writeText(t).then(function(){$('cpok').textContent='Copiato'})}else{var r=document.createRange();r.selectNode($('y'));getSelection().removeAllRanges();getSelection().addRange(r);document.execCommand('copy');$('cpok').textContent='Copiato'}}
</script></body></html>)HAHTML";
