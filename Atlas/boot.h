const char html[] =
    R"html(<!doctype html><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>Work S3</title>
<style>body{background:#101929;color:white;font:16px system-ui;margin:5vh auto;width:min(94%,400px)}button,input,select{background:#253854;color:white;border:0;border-radius:10px;padding:13px;font-size:17px;margin:3px}button:active{background:teal}#keys{display:grid;grid-template-columns:repeat(4,1fr)}h2,output{color:#65efca}</style>
<h2>WORK / S3</h2><button onclick="go('h')">Домой</button><button onclick="go('n')">Далее</button><button onclick="go('o')">ОК</button>
<h3>Калькулятор</h3><output id=res>0</output><div id=keys></div>
<h3>Записать задачу</h3><select id=slot></select><input id=val maxlength=20 placeholder="До 20 символов"><button onclick="go('t'+slot.value+val.value)">Записать</button><p>Пустая строка очищает выбранную задачу.</p><p id=msg></p>
<script>
for(let [i,c] of [...'789/456*123-0.=+C<~%'].entries()){let b=document.createElement('button');b.textContent=c=='~'?'±':c;b.onclick=()=>go('c'+i);keys.append(b)}
for(let i=0;i<8;i++)slot.add(new Option(i+1,i))
async function go(v){try{let r=await fetch('/do',{method:'POST',headers:{'X-Work':'1'},body:v});if(!r.ok)throw Error();res.textContent=await r.text();msg.textContent='Готово'}catch{msg.textContent='Проверь Wi-Fi и экран'}}
</script>)html";
void setup() {
  Serial.begin(115200);
  startKeys();
  launchPanel();
  discover();
  menu = 0;
  app = 13;
  pinMode(0, INPUT_PULLUP);
  startUSB();
  Pointer::begin();
  SPI.begin(12, -1, 11, 10);
  lcd.initR(INITR_BLACKTAB);
  lcd.setRotation(1);
  lcd.setSPISpeed(8000000);
  prefs.begin("workS3");
  netStart();
  done = prefs.getUInt("done", 0);
  for (int i = 0; i < 8; i++)
    task[i] = prefs.getString(String(i).c_str(), "");
  mouseQ = xQueueCreate(6, 1);
  note = prefs.getString("note", "");
  python("print(6*7)");
  Serial.printf("[ATLAS] keys=%d psram=%u py=%s\n", keysOn, ESP.getPsramSize(),
                body.c_str());
  pass = "ws" + String(esp_random(), HEX) + "76";
  const char *hdr[] = {"X-Work"};
  web.collectHeaders(hdr, 1);
  web.on("/", HTTP_GET,
         [] { web.send(200, "text/html; charset=utf-8", html); });
  web.on("/do", HTTP_POST, [] {
    if (mode || (app >= 10 && app != 13)) {
      web.send(403);
      return;
    }
    String v = web.arg("plain");
    if (web.header("X-Work") != "1" || !v.length() || v.length() > 42) {
      web.send(400);
      return;
    }
    if (v[0] == 'c' && v.substring(1).toInt() < 20 &&
        v.substring(1).toInt() >= 0) {
      app = 1;
      idx = v.substring(1).toInt();
      calc(pad[idx]);
    } else if (v[0] == 't' && v[1] >= '0' && v[1] <= '7') {
      app = 2;
      idx = v[1] - 48;
      task[idx] = v.substring(2);
      prefs.putString(String(idx).c_str(), task[idx]);
      done &= ~(1 << idx);
      prefs.putUInt("done", done);
    } else if (!mode && (app < 10 || app == 13) &&
               (v == "h" || ((v == "n" || v == "o") && app != 4)))
      action(v[0]);
    paint();
    web.send(200, "text/plain", num);
  });
  paint();
}
