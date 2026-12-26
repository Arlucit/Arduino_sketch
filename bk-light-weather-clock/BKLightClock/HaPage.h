// Copyright (c) 2026 BancoLab. Licenza PolyForm Noncommercial 1.0.0 (file LICENSE); uso commerciale: vedi COMMERCIAL.md
// Pagina /ha: limiti del contatore e configurazione guidata per Home Assistant (genera il file YAML da copiare)
#pragma once
static const char HA_PAGE[] PROGMEM = R"HAHTML(<!doctype html><html lang="it"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Home Assistant - B.K. Light Clock</title>
<style>body{font-family:system-ui,sans-serif;background:#10131a;color:#e6e9ef;margin:0;padding:16px;max-width:760px;margin:auto}
h1{font-size:20px}h2{font-size:16px;margin-top:26px}label{display:block;margin:10px 0 4px;font-size:13px;color:#9aa3b5}
input{width:100%;box-sizing:border-box;padding:9px;border-radius:8px;border:1px solid #2b3345;background:#171c27;color:#fff;font-size:15px}
button{margin-top:12px;padding:10px 16px;border:0;border-radius:8px;background:#3b82f6;color:#fff;font-size:15px}
pre{background:#0b0e14;border:1px solid #2b3345;border-radius:8px;padding:12px;overflow:auto;font-size:12px;max-height:420px}
.s{font-size:13px;color:#9aa3b5}.ok{color:#3ddc84}a{color:#7cb2ff}</style></head><body>
<h1>Home Assistant</h1>
<p class="s">Qui imposti i limiti del contatore e ottieni il file da copiare in Home Assistant per avere consumi sul pannello e comandi (luce, stile, messaggio). <a href="/">Torna alle impostazioni</a></p>
<div id="st" class="s">Stato: ...</div>
<h2>LED della scheda</h2>
<p class="s">Il LED colorato sulla scheda: <b style="color:#f44">rosso</b> niente Wi-Fi, <b style="color:#fa0">arancio</b> Wi-Fi ok ma pannello non collegato, <b style="color:#3d6">verde</b> pannello collegato, <b style="color:#4af">blu</b> traffico di rete. Con 0% resta spento. Si regola anche da Home Assistant e da Alexa.</p>
<label>Luminosit&agrave; del LED: <span id="lv">20</span>%</label><input id="lb" type="range" min="0" max="100" value="20" oninput="$('lv').textContent=this.value" onchange="setLed(this.value)">
<h2>1. Limiti del contatore</h2>
<label>Limite di giorno (kW)</label><input id="ld" type="number" step="0.1" value="3.3">
<label>Limite 23:30-07:00, domenica e festivi (kW)</label><input id="ln" type="number" step="0.1" value="6">
<label>Secondi della pagina consumi (3-120)</label><input id="sn" type="number" step="1" min="3" max="120" value="8">
<label>Secondi con consumi oltre l'85% del limite (3-120)</label><input id="sa" type="number" step="1" min="3" max="120" value="20">
<button onclick="saveLim()">Salva limiti e tempi</button> <span id="ok" class="ok"></span>
<h2>2. Alexa</h2>
<p class="s">La scheda si presenta ad Alexa come tre lampade (non servono abbonamenti). Dopo aver scelto i nomi, di' <b>"Alexa, cerca dispositivi"</b> (o dall'app Alexa: Dispositivi, Aggiungi, Luce, Philips Hue). Poi: "Alexa, accendi <i>nome</i>", "imposta <i>nome</i> al 50%". La luminosit&agrave; dello <b>stile</b> sceglie lo stile dell'orologio (0% = primo, 100% = ultimo). Se cambi i nomi, cerca di nuovo i dispositivi.</p>
<label>Nome del pannello</label><input id="n1" value="Pannello orologio">
<label>Nome dello stile</label><input id="n2" value="Stile orologio">
<label>Nome del LED della scheda</label><input id="n3" value="LED scheda">
<button onclick="saveAx()">Salva nomi</button> <span id="axok" class="ok"></span>
<h2>3. I tuoi sensori in Home Assistant</h2>
<label>Sensore della potenza istantanea (W)</label><input id="ep" value="sensor.shelly_potenza">
<label>Sensore dell'energia di oggi (kWh)</label><input id="ek" value="sensor.shelly_energia_oggi">
<button onclick="gen()">Genera configurazione</button>
<h2>4. Cosa fare in Home Assistant</h2>
<p class="s">Copia il testo qui sotto in <b>/config/packages/bkclock.yaml</b> (se non hai la cartella <i>packages</i>, aggiungi sotto <i>homeassistant:</i> in configuration.yaml la riga <b>packages: !include_dir_named packages</b>), poi riavvia Home Assistant. Compaiono luce, stile, messaggio, pulsante di riavvio e l'invio automatico dei consumi.</p>
<button onclick="cp()">Copia</button> <span id="cpok" class="ok"></span>
<pre id="y">Premi "Genera configurazione".</pre>
<script>
var H=location.host;
function $(i){return document.getElementById(i)}
fetch('/api/ha/limits').then(function(r){return r.json()}).then(function(d){$('ld').value=d.day;$('sn').value=d.sec;$('sa').value=d.seca;$('ln').value=d.night});
function stato(){fetch('/api/ha/state').then(function(r){return r.json()}).then(function(d){
$('st').innerHTML='Stato: pannello '+(d.panel?'collegato':'non collegato')+' - luce '+(d.on?'accesa':'spenta')+' - consumi da Home Assistant: '+(d.fresh?'<span class="ok">arrivano</span> ('+d.w+' W, limite '+d.limit+' kW)':'non ancora ricevuti')+' - versione '+d.fw;if(d.led!==undefined&&Date.now()-ledSet>4000&&document.activeElement!==$('lb')){$('lb').value=d.led;$('lv').textContent=d.led}}).catch(function(){})}
stato();setInterval(stato,5000);
fetch('/api/ha/alexa').then(function(r){return r.json()}).then(function(d){$('n1').value=d.n1;$('n2').value=d.n2;$('n3').value=d.n3||'LED scheda'});
function saveAx(){fetch('/api/ha/alexa?n1='+encodeURIComponent($('n1').value)+'&n2='+encodeURIComponent($('n2').value)+'&n3='+encodeURIComponent($('n3').value),{method:'POST'}).then(function(){$('axok').textContent='Salvato: ora cerca di nuovo i dispositivi con Alexa';setTimeout(function(){$('axok').textContent=''},5000)})}
var ledSet=0;function setLed(v){ledSet=Date.now();fetch('/api/ha/led?br='+v,{method:'POST'})}
function saveLim(){fetch('/api/ha/limits?day='+$('ld').value+'&night='+$('ln').value+'&sec='+$('sn').value+'&seca='+$('sa').value,{method:'POST'}).then(function(){$('ok').textContent='Salvato';setTimeout(function(){$('ok').textContent=''},2500)})}
function gen(){
var u='http://'+H+'/api/';
var a=[
'rest_command:',
'  bkclock_power:',
'    url: "'+u+'ha/power?w={{ w }}&kwh={{ kwh }}"',
'    method: post',
'    timeout: 5',
'  bkclock_on:',
'    url: "'+u+'ha/cmd?on=1{% if br is defined %}&br={{ br }}{% endif %}"',
'    method: post',
'    timeout: 5',
'  bkclock_off:',
'    url: "'+u+'ha/cmd?on=0"',
'    method: post',
'    timeout: 5',
'  bkclock_style:',
'    url: "'+u+'ha/cmd?style={{ style }}"',
'    method: post',
'    timeout: 5',
'  bkclock_msg:',
'    url: "'+u+'ha/cmd?msg={{ msg | urlencode }}"',
'    method: post',
'    timeout: 5',
'  bkclock_led:',
'    url: "'+u+'ha/led?br={{ br }}"',
'    method: post',
'    timeout: 5',
'  bkclock_reboot:',
'    url: "'+u+'reboot"',
'    method: post',
'    timeout: 5',
'',
'sensor:',
'  - platform: rest',
'    name: bkclock_stato',
'    unique_id: bkclock_stato',
'    resource: http://'+H+'/api/ha/state',
'    scan_interval: 15',
'    timeout: 5',
'    value_template: "{{ value_json.fw }}"',
'    json_attributes: ["on", br, style, w, kwh, limit, fresh, panel, ram, led]',
'',
'input_text:',
'  bkclock_messaggio:',
'    name: "BK Clock messaggio"',
'    max: 150',
'',
'template:',
'  - light:',
'      - name: "Pannello BK Clock"',
'        unique_id: bkclock_pannello',
'        state: "{{ state_attr(\'sensor.bkclock_stato\', \'on\') == true }}"',
'        level: "{{ state_attr(\'sensor.bkclock_stato\', \'br\') | int(150) }}"',
'        turn_on:',
'          - action: rest_command.bkclock_on',
'            data:',
'              br: "{{ brightness | default(state_attr(\'sensor.bkclock_stato\', \'br\') | int(150)) }}"',
'        turn_off:',
'          - action: rest_command.bkclock_off',
'        set_level:',
'          - action: rest_command.bkclock_on',
'            data:',
'              br: "{{ brightness }}"',
'      - name: "LED scheda BK Clock"',
'        unique_id: bkclock_led',
'        state: "{{ state_attr(\'sensor.bkclock_stato\', \'led\') | int(0) > 0 }}"',
'        level: "{{ (state_attr(\'sensor.bkclock_stato\', \'led\') | int(0) * 255 / 100) | round(0) }}"',
'        turn_on:',
'          - action: rest_command.bkclock_led',
'            data:',
'              br: "{{ ((brightness | default(51)) * 100 / 255) | round(0) | int }}"',
'        turn_off:',
'          - action: rest_command.bkclock_led',
'            data:',
'              br: 0',
'        set_level:',
'          - action: rest_command.bkclock_led',
'            data:',
'              br: "{{ (brightness * 100 / 255) | round(0) | int }}"',
'  - number:',
'      - name: "BK Clock stile orologio"',
'        unique_id: bkclock_stile',
'        min: 0',
'        max: 7',
'        step: 1',
'        state: "{{ state_attr(\'sensor.bkclock_stato\', \'style\') | int(0) }}"',
'        set_value:',
'          - action: rest_command.bkclock_style',
'            data:',
'              style: "{{ value | int }}"',
'  - button:',
'      - name: "BK Clock riavvia"',
'        unique_id: bkclock_riavvia',
'        press:',
'          - action: rest_command.bkclock_reboot',
'',
'automation:',
'  - alias: "BK Clock: consumi sul pannello"',
'    id: bkclock_consumi',
'    mode: single',
'    max_exceeded: silent',
'    trigger:',
'      - platform: time_pattern',
'        seconds: "/10"',
'    condition:',
'      - condition: template',
'        value_template: "{{ states(\''+$('ep').value+'\') not in [\'unknown\', \'unavailable\'] }}"',
'    action:',
'      - action: rest_command.bkclock_power',
'        data:',
'          w: "{{ states(\''+$('ep').value+'\') | float(0) | round(0) }}"',
'          kwh: "{{ states(\''+$('ek').value+'\') | float(0) | round(2) }}"',
'  - alias: "BK Clock: messaggio sul pannello"',
'    id: bkclock_messaggio',
'    mode: queued',
'    trigger:',
'      - platform: state',
'        entity_id: input_text.bkclock_messaggio',
'    condition:',
'      - condition: template',
'        value_template: "{{ trigger.to_state.state | trim not in [\'\', \'unknown\'] }}"',
'    action:',
'      - action: rest_command.bkclock_msg',
'        data:',
'          msg: "{{ trigger.to_state.state }}"'
];
$('y').textContent=a.join('\n');
}
function cp(){var t=$('y').textContent;if(navigator.clipboard){navigator.clipboard.writeText(t).then(function(){$('cpok').textContent='Copiato'})}else{var r=document.createRange();r.selectNode($('y'));getSelection().removeAllRanges();getSelection().addRange(r);document.execCommand('copy');$('cpok').textContent='Copiato'}}
</script></body></html>)HAHTML";
