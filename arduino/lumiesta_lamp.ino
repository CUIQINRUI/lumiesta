// Lumiesta lamp
// - 팔베개 플렉스 센서 값을 0.1초마다 컴퓨터(웹사이트/앱)로 보내요.
// - 앱에서 "OFF"가 오면 빛이 서서히 꺼지고, "ON"이 오면 다시 켜져요.
//
// 배선 (기본값, 다르면 아래 핀 번호만 바꾸세요)
//   플렉스 센서: 한쪽 다리 → 5V, 다른 다리 → A0
//                A0 → 10kΩ 저항 → GND   (전압 분배)
//   조명: 9번 핀(PWM, ~ 표시 있는 핀) → LED 또는 MOSFET 게이트
//         LED를 바로 꽂을 때는 220Ω 저항을 꼭 같이 연결하세요.
//
// 업로드 후에는 아두이노 IDE의 시리얼 모니터를 닫아야 브라우저가 연결할 수 있어요.

const int FLEX_PIN = A0;
const int LED_PIN  = 9;

const unsigned long SEND_MS   = 100;   // 센서 값 보내는 간격 (0.1초)
const unsigned long FADE_OFF_MS = 8000; // 꺼질 때 걸리는 시간 (8초)
const unsigned long FADE_ON_MS  = 3000; // 켜질 때 걸리는 시간 (3초)
const int MAX_BRIGHT = 255;             // 켜졌을 때 밝기 (0~255)

// true로 바꾸면, 타이머가 돌지 않을 때 센서를 구부린 만큼 빛이 줄어들어요.
const bool BEND_DIM = false;

// ---------------------------------------------------------------
float level = 1.0;          // 지금 밝기 0.0 ~ 1.0
float fromLevel = 1.0, toLevel = 1.0;
unsigned long fadeStart = 0, fadeLen = 0;
bool napping = false;       // 앱에서 OFF를 받은 뒤 ON을 받기 전까지

int restValue = -1;         // 켰을 때 센서 값 (안 구부린 상태)
unsigned long lastSend = 0;
String line = "";

int readFlex() {            // 4번 읽어서 평균 (값 흔들림 줄이기)
  long sum = 0;
  for (int i = 0; i < 4; i++) sum += analogRead(FLEX_PIN);
  return sum / 4;
}

void fadeTo(float target, unsigned long ms) {
  fromLevel = level;
  toLevel = target;
  fadeStart = millis();
  fadeLen = ms;
}

void writeLight(float v) {  // 눈으로 보기에 고르게 줄어들도록 감마 보정
  v = constrain(v, 0.0, 1.0);
  analogWrite(LED_PIN, (int)(pow(v, 2.2) * MAX_BRIGHT + 0.5));
}

void handleCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();
  if (cmd == "OFF") {
    napping = true;
    fadeTo(0.0, FADE_OFF_MS);
    Serial.println("# light off");     // '#'로 시작하는 줄은 웹사이트가 무시해요
  } else if (cmd == "ON") {
    napping = false;
    fadeTo(1.0, FADE_ON_MS);
    Serial.println("# light on");
  }
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(9600);
  writeLight(level);
  delay(200);
  restValue = readFlex();
  Serial.println("# lumiesta ready");
}

void loop() {
  unsigned long now = millis();

  // 1. 앱에서 오는 명령 읽기 (한 줄 단위)
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (line.length() > 0) handleCommand(line);
      line = "";
    } else if (line.length() < 16) {
      line += c;
    }
  }

  // 2. 센서 값 보내기
  int flex = readFlex();
  if (now - lastSend >= SEND_MS) {
    lastSend = now;
    Serial.println(flex);
  }

  // 3. 밝기 계산
  if (fadeLen > 0) {
    float p = (float)(now - fadeStart) / fadeLen;
    if (p >= 1.0) { p = 1.0; fadeLen = 0; }
    float e = p * p * (3 - 2 * p);           // 부드럽게 시작하고 끝나게
    level = fromLevel + (toLevel - fromLevel) * e;
  } else if (BEND_DIM && !napping) {
    // 안 구부림 약 40, 꾹 구부림 약 950, 흔들림 ±20 → 40 이하는 무시하고 800쯤 바뀌면 완전히 어두워짐
    float bend = max(0, abs(flex - restValue) - 40) / 800.0;
    float target = 1.0 - constrain(bend, 0.0, 1.0);
    level += (target - level) * 0.08;
  }
  writeLight(level);

  delay(10);
}
