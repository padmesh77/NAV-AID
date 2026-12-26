#include <WiFi.h>
#include <esp_now.h>
#include <ArduTFLite.h>
#include "MissMinutes_model.h"

// =====================================================
// NAV-AID - FINALS DEMONSTRATION
// JUNCTION ESP32
// WITH RE-ARM FOR REPEATED AMBULANCE RUNS
// =====================================================


// =====================================================
// TRAFFIC LIGHT PINS
// =====================================================

// ROAD A
#define A_RED       13
#define A_AMBER     12
#define A_GREEN     14

// ROAD B
#define B_RED       27
#define B_AMBER     26
#define B_GREEN     25

// ROAD C
#define C_RED       16
#define C_AMBER     17
#define C_GREEN     18

// ROAD D
#define D_RED       21
#define D_AMBER     22
#define D_GREEN     23

// BUZZER
#define BUZZER      33


// =====================================================
// AUTHENTICATION
// =====================================================

const char VALID_AUTH_KEY[] = "NAVAID01";


// =====================================================
// AMBULANCE PACKET
// MUST MATCH AMBULANCE ESP32
// =====================================================

typedef struct AmbulancePacket {

  int ambulanceID;
  char authKey[10];
  bool emergency;
  float distance;
  float speed;

} AmbulancePacket;

AmbulancePacket receivedData;


// =====================================================
// MISSMINUTES AI SCALER
// =====================================================

const float INPUT_MEAN[3] = {
  319.18928571,
  43.27214286,
  0.59142857
};

const float INPUT_SCALE[3] = {
  205.09108924,
  22.70228613,
  0.71128513
};


// =====================================================
// TENSORFLOW MEMORY
// =====================================================

constexpr int TENSOR_ARENA_SIZE = 16 * 1024;

byte tensorArena[TENSOR_ARENA_SIZE];


// =====================================================
// AI DECISIONS
// =====================================================

enum AIDecision {

  AI_WAIT = 0,
  AI_PREPARE = 1,
  AI_PRIORITY = 2

};

AIDecision aiDecision = AI_WAIT;


// =====================================================
// AMBULANCE DATA
// =====================================================

float ambulanceDistance = 1000.0;

float ambulanceSpeed = 0.0;

int ambulanceID = 0;

bool authenticated = false;

bool emergencyActive = false;

volatile bool newPacketAvailable = false;


// =====================================================
// TREND
//
// +1 = APPROACHING
//  0 = STABLE
// -1 = MOVING AWAY
// =====================================================

float previousDistance = -1.0;

float approachTrend = 0;

const float TREND_TOLERANCE = 2.0;


// =====================================================
// DISTANCE THRESHOLDS
// =====================================================

// Ambulance session can begin below this
const float DETECTION_DISTANCE = 800.0;

// Physical PREPARE
const float PREPARE_DISTANCE = 500.0;

// Physical PRIORITY
const float PRIORITY_DISTANCE = 250.0;

// Return to normal after moving away
const float RETURN_DISTANCE = 300.0;

// Distance increase from minimum needed
// to confirm pot direction reversal
const float REVERSAL_CONFIRM_DISTANCE = 15.0;

// IMPORTANT:
// After completing one ambulance run,
// distance must return above this value
// before another ambulance can be accepted.
const float REARM_DISTANCE = 750.0;


// =====================================================
// NORMAL TRAFFIC
// =====================================================

enum NormalPhase {

  NORMAL_RED,
  NORMAL_AMBER,
  NORMAL_GREEN

};

NormalPhase normalPhase = NORMAL_RED;


// 0 = A
// 1 = B
// 2 = C
// 3 = D

int normalRoad = 0;

unsigned long normalTimer = 0;


const unsigned long RED_TIME = 5000;

const unsigned long AMBER_TIME = 2000;

const unsigned long GREEN_TIME = 5000;


// =====================================================
// JUNCTION PHYSICAL STATES
// =====================================================

enum JunctionState {

  STATE_NORMAL,

  STATE_PREPARE,

  STATE_ALL_RED,

  STATE_A_AMBER,

  STATE_PRIORITY,

  STATE_EXIT_AMBER,

  STATE_EXIT_RED

};

JunctionState junctionState = STATE_NORMAL;

unsigned long stateTimer = 0;


// =====================================================
// AMBULANCE SESSION
// =====================================================

bool ambulanceSession = false;


// =====================================================
// NEW RE-ARM LOGIC
// =====================================================

// Initially true so the FIRST ambulance
// demonstration can start normally.

bool systemArmed = true;


// After first ambulance exits:
// systemArmed becomes false.
//
// It becomes true again only when
// distance >= 750m.


// =====================================================
// MOVEMENT / CROSSING
// =====================================================

bool movingAway = false;

float minimumDistanceSeen = 1000.0;


// =====================================================
// SAVE INTERRUPTED NORMAL TRAFFIC
// =====================================================

int interruptedRoad = 0;

NormalPhase interruptedPhase = NORMAL_RED;


// =====================================================
// TELEMETRY
// =====================================================

unsigned long lastTelemetry = 0;

const unsigned long TELEMETRY_INTERVAL = 500;


// =====================================================
// BUZZER
// =====================================================

void buzzerOff() {

  noTone(BUZZER);

  digitalWrite(BUZZER, LOW);
}


void buzzerPrepare() {

  if ((millis() / 400) % 2 == 0) {

    tone(BUZZER, 2000);

  }

  else {

    noTone(BUZZER);
  }
}


void buzzerPriority() {

  tone(BUZZER, 2500);
}


// =====================================================
// TRAFFIC LIGHT BASIC FUNCTIONS
// =====================================================

void allLightsOff() {

  digitalWrite(A_RED, LOW);
  digitalWrite(A_AMBER, LOW);
  digitalWrite(A_GREEN, LOW);

  digitalWrite(B_RED, LOW);
  digitalWrite(B_AMBER, LOW);
  digitalWrite(B_GREEN, LOW);

  digitalWrite(C_RED, LOW);
  digitalWrite(C_AMBER, LOW);
  digitalWrite(C_GREEN, LOW);

  digitalWrite(D_RED, LOW);
  digitalWrite(D_AMBER, LOW);
  digitalWrite(D_GREEN, LOW);
}


// =====================================================
// ALL RED
// =====================================================

void showAllRed() {

  allLightsOff();

  digitalWrite(A_RED, HIGH);
  digitalWrite(B_RED, HIGH);
  digitalWrite(C_RED, HIGH);
  digitalWrite(D_RED, HIGH);
}


// =====================================================
// SHOW ONE ROAD AMBER
// =====================================================

void showRoadAmber(int road) {

  showAllRed();


  if (road == 0) {

    digitalWrite(A_RED, LOW);

    digitalWrite(A_AMBER, HIGH);
  }


  else if (road == 1) {

    digitalWrite(B_RED, LOW);

    digitalWrite(B_AMBER, HIGH);
  }


  else if (road == 2) {

    digitalWrite(C_RED, LOW);

    digitalWrite(C_AMBER, HIGH);
  }


  else if (road == 3) {

    digitalWrite(D_RED, LOW);

    digitalWrite(D_AMBER, HIGH);
  }
}


// =====================================================
// SHOW ONE ROAD GREEN
// =====================================================

void showRoadGreen(int road) {

  showAllRed();


  if (road == 0) {

    digitalWrite(A_RED, LOW);

    digitalWrite(A_GREEN, HIGH);
  }


  else if (road == 1) {

    digitalWrite(B_RED, LOW);

    digitalWrite(B_GREEN, HIGH);
  }


  else if (road == 2) {

    digitalWrite(C_RED, LOW);

    digitalWrite(C_GREEN, HIGH);
  }


  else if (road == 3) {

    digitalWrite(D_RED, LOW);

    digitalWrite(D_GREEN, HIGH);
  }
}


// =====================================================
// PRINT ROAD NAME
// =====================================================

void printRoad(int road) {

  if (road == 0) {

    Serial.print("A");
  }

  else if (road == 1) {

    Serial.print("B");
  }

  else if (road == 2) {

    Serial.print("C");
  }

  else {

    Serial.print("D");
  }
}


// =====================================================
// NORMAL TRAFFIC CYCLE
// =====================================================

void runNormalTraffic() {


  // ===================================================
  // RED
  // ===================================================

  if (normalPhase == NORMAL_RED) {

    showAllRed();

    buzzerOff();


    if (millis() - normalTimer >= RED_TIME) {


      normalPhase = NORMAL_AMBER;

      normalTimer = millis();


      Serial.print("NORMAL: Road ");

      printRoad(normalRoad);

      Serial.println(" -> AMBER");
    }
  }


  // ===================================================
  // AMBER
  // ===================================================

  else if (normalPhase == NORMAL_AMBER) {

    showRoadAmber(normalRoad);

    buzzerOff();


    if (millis() - normalTimer >= AMBER_TIME) {


      normalPhase = NORMAL_GREEN;

      normalTimer = millis();


      Serial.print("NORMAL: Road ");

      printRoad(normalRoad);

      Serial.println(" -> GREEN");
    }
  }


  // ===================================================
  // GREEN
  // ===================================================

  else if (normalPhase == NORMAL_GREEN) {

    showRoadGreen(normalRoad);

    buzzerOff();


    if (millis() - normalTimer >= GREEN_TIME) {


      Serial.print("NORMAL: Road ");

      printRoad(normalRoad);

      Serial.println(" GREEN COMPLETE");


      normalRoad++;


      if (normalRoad > 3) {

        normalRoad = 0;
      }


      normalPhase = NORMAL_RED;

      normalTimer = millis();
    }
  }
}


// =====================================================
// TREND CALCULATION
// =====================================================

void calculateTrend(float newDistance) {


  if (previousDistance < 0) {

    previousDistance = newDistance;

    approachTrend = 0;

    return;
  }


  float difference =
    newDistance - previousDistance;


  // Distance decreasing
  if (difference < -TREND_TOLERANCE) {

    approachTrend = 1;
  }


  // Distance increasing
  else if (difference > TREND_TOLERANCE) {

    approachTrend = -1;
  }


  // Stable
  else {

    approachTrend = 0;
  }


  previousDistance = newDistance;
}


// =====================================================
// MISSMINUTES AI
// =====================================================

AIDecision runMissMinutes(
  float distance,
  float speed,
  float trend
) {


  float d =
    (distance - INPUT_MEAN[0]) /
    INPUT_SCALE[0];


  float s =
    (speed - INPUT_MEAN[1]) /
    INPUT_SCALE[1];


  float t =
    (trend - INPUT_MEAN[2]) /
    INPUT_SCALE[2];


  modelSetInput(d, 0);

  modelSetInput(s, 1);

  modelSetInput(t, 2);


  if (!modelRunInference()) {

    Serial.println(
      "AI INFERENCE FAILED"
    );

    return AI_WAIT;
  }


  float waitScore =
    modelGetOutput(0);


  float prepareScore =
    modelGetOutput(1);


  float priorityScore =
    modelGetOutput(2);


  AIDecision result =
    AI_WAIT;


  float highest =
    waitScore;


  if (prepareScore > highest) {

    highest =
      prepareScore;

    result =
      AI_PREPARE;
  }


  if (priorityScore > highest) {

    highest =
      priorityScore;

    result =
      AI_PRIORITY;
  }


  // ===================================================
  // PRINT AI RESULT
  // ===================================================

  Serial.println();

  Serial.println(
    "========== MISSMINUTES AI =========="
  );


  Serial.print("Distance : ");

  Serial.print(distance, 1);

  Serial.println(" m");


  Serial.print("Speed    : ");

  Serial.print(speed, 1);

  Serial.println(" km/h");


  Serial.print("Trend    : ");


  if (trend == 1) {

    Serial.println(
      "APPROACHING"
    );
  }


  else if (trend == -1) {

    Serial.println(
      "MOVING AWAY"
    );
  }


  else {

    Serial.println(
      "STABLE"
    );
  }


  Serial.println(
    "------------------------------------"
  );


  Serial.print("WAIT     : ");

  Serial.print(
    waitScore * 100.0,
    2
  );

  Serial.println("%");


  Serial.print("PREPARE  : ");

  Serial.print(
    prepareScore * 100.0,
    2
  );

  Serial.println("%");


  Serial.print("PRIORITY : ");

  Serial.print(
    priorityScore * 100.0,
    2
  );

  Serial.println("%");


  Serial.println(
    "------------------------------------"
  );


  Serial.print(
    "AI DECISION : "
  );


  if (result == AI_WAIT) {

    Serial.println("WAIT");
  }


  else if (result == AI_PREPARE) {

    Serial.println("PREPARE");
  }


  else {

    Serial.println("PRIORITY");
  }


  Serial.println(
    "===================================="
  );


  return result;
}


// =====================================================
// START PREPARE
// =====================================================

void startPrepare() {


  interruptedRoad =
    normalRoad;


  interruptedPhase =
    normalPhase;


  junctionState =
    STATE_PREPARE;


  stateTimer =
    millis();


  Serial.println();

  Serial.println(
    "####################################"
  );

  Serial.println(
    "PHYSICAL JUNCTION = PREPARE"
  );


  Serial.print(
    "Distance = "
  );

  Serial.print(
    ambulanceDistance,
    1
  );

  Serial.println(" m");


  Serial.print(
    "Interrupted Road = "
  );

  printRoad(
    interruptedRoad
  );

  Serial.println();


  Serial.println(
    "Safe amber transition starting"
  );

  Serial.println(
    "####################################"
  );
}


// =====================================================
// START ROAD A PRIORITY
// =====================================================

void startPriorityTransition() {


  junctionState =
    STATE_A_AMBER;


  stateTimer =
    millis();


  Serial.println();

  Serial.println(
    "####################################"
  );

  Serial.println(
    "PRIORITY TRANSITION"
  );

  Serial.println(
    "ROAD A -> AMBER"
  );

  Serial.println(
    "####################################"
  );
}


// =====================================================
// START EXIT
// =====================================================

void startExit() {


  junctionState =
    STATE_EXIT_AMBER;


  stateTimer =
    millis();


  Serial.println();

  Serial.println(
    "####################################"
  );

  Serial.println(
    "AMBULANCE CLEAR"
  );

  Serial.println(
    "RELEASING PRIORITY"
  );

  Serial.println(
    "ROAD A -> AMBER"
  );

  Serial.println(
    "####################################"
  );
}


// =====================================================
// RUN PHYSICAL JUNCTION
// =====================================================

void runJunction() {


  // ===================================================
  // NORMAL TRAFFIC
  // ===================================================

  if (junctionState ==
      STATE_NORMAL) {


    runNormalTraffic();


    // Start PREPARE only if:
    //
    // 1. System is armed
    // 2. Ambulance session exists
    // 3. Ambulance is approaching/not moving away
    // 4. Distance <=500m

    if (systemArmed &&
        ambulanceSession &&
        approachTrend != -1 &&
        ambulanceDistance <=
        PREPARE_DISTANCE) {


      startPrepare();
    }


    return;
  }


  // ===================================================
  // PREPARE
  // ===================================================

  if (junctionState ==
      STATE_PREPARE) {


    buzzerPrepare();


    // If interrupted road was
    // GREEN or AMBER:
    // show its AMBER.

    if (interruptedPhase ==
          NORMAL_GREEN ||
        interruptedPhase ==
          NORMAL_AMBER) {


      showRoadAmber(
        interruptedRoad
      );
    }


    // If interrupted during RED,
    // remain all-red.

    else {


      showAllRed();
    }


    // Amber for 2 seconds

    if (millis() -
        stateTimer >= 2000) {


      junctionState =
        STATE_ALL_RED;


      stateTimer =
        millis();


      Serial.println(
        "PHYSICAL JUNCTION = ALL RED"
      );
    }


    return;
  }


  // ===================================================
  // ALL RED / WAITING FOR <=250m
  // ===================================================

  if (junctionState ==
      STATE_ALL_RED) {


    showAllRed();


    buzzerPrepare();


    if (!movingAway &&
        ambulanceDistance <=
        PRIORITY_DISTANCE) {


      startPriorityTransition();
    }


    return;
  }


  // ===================================================
  // ROAD A AMBER
  // ===================================================

  if (junctionState ==
      STATE_A_AMBER) {


    showRoadAmber(0);


    buzzerPrepare();


    if (millis() -
        stateTimer >= 2000) {


      junctionState =
        STATE_PRIORITY;


      Serial.println();

      Serial.println(
        "####################################"
      );

      Serial.println(
        "PHYSICAL JUNCTION = PRIORITY"
      );

      Serial.println(
        "ROAD A = GREEN"
      );

      Serial.println(
        "####################################"
      );
    }


    return;
  }


  // ===================================================
  // ROAD A PRIORITY
  // ===================================================

  if (junctionState ==
      STATE_PRIORITY) {


    showRoadGreen(0);


    buzzerPriority();


    // Once ambulance has reversed direction
    // and moved beyond 300m:
    // release priority.

    if (movingAway &&
        ambulanceDistance >
        RETURN_DISTANCE) {


      startExit();
    }


    return;
  }


  // ===================================================
  // EXIT - ROAD A AMBER
  // ===================================================

  if (junctionState ==
      STATE_EXIT_AMBER) {


    showRoadAmber(0);


    buzzerPrepare();


    if (millis() -
        stateTimer >= 2000) {


      junctionState =
        STATE_EXIT_RED;


      stateTimer =
        millis();


      Serial.println(
        "EXIT: ALL ROADS RED"
      );
    }


    return;
  }


  // ===================================================
  // EXIT - ALL RED
  // ===================================================

  if (junctionState ==
      STATE_EXIT_RED) {


    showAllRed();


    buzzerOff();


    if (millis() -
        stateTimer >= 1000) {


      // ===============================================
      // FINISH CURRENT AMBULANCE SESSION
      // ===============================================

      ambulanceSession =
        false;


      movingAway =
        false;


      minimumDistanceSeen =
        1000.0;


      // ===============================================
      // VERY IMPORTANT:
      //
      // DISARM SYSTEM.
      //
      // It cannot accept another ambulance
      // until pot returns to >=750m.
      // ===============================================

      systemArmed =
        false;


      // Reset trend history

      previousDistance =
        ambulanceDistance;


      approachTrend =
        0;


      // ===============================================
      // RESTORE NORMAL TRAFFIC
      // ===============================================

      junctionState =
        STATE_NORMAL;


      // Resume from Road B

      normalRoad =
        1;


      normalPhase =
        NORMAL_RED;


      normalTimer =
        millis();


      Serial.println();

      Serial.println(
        "####################################"
      );

      Serial.println(
        "NORMAL TRAFFIC RESTORED"
      );

      Serial.println(
        "SYSTEM TEMPORARILY DISARMED"
      );

      Serial.println(
        "RETURN POT ABOVE 750m TO RE-ARM"
      );

      Serial.println(
        "####################################"
      );
    }


    return;
  }
}


// =====================================================
// PROCESS AMBULANCE DATA
// =====================================================

void processAmbulanceData() {


  if (!newPacketAvailable) {

    return;
  }


  newPacketAvailable =
    false;


  // ===================================================
  // RUN AI
  // ===================================================

  aiDecision =
    runMissMinutes(

      ambulanceDistance,

      ambulanceSpeed,

      approachTrend

    );


  // ===================================================
  // RE-ARM SYSTEM
  //
  // This is the important second-run fix.
  // ===================================================

  if (!systemArmed &&
      ambulanceDistance >=
      REARM_DISTANCE) {


    systemArmed =
      true;


    ambulanceSession =
      false;


    movingAway =
      false;


    minimumDistanceSeen =
      ambulanceDistance;


    // Reset trend reference here so the
    // next downward movement is cleanly
    // recognised as APPROACHING.

    previousDistance =
      ambulanceDistance;


    approachTrend =
      0;


    Serial.println();

    Serial.println(
      "####################################"
    );

    Serial.println(
      "SYSTEM RE-ARMED"
    );

    Serial.println(
      "READY FOR NEXT AMBULANCE"
    );

    Serial.println(
      "Start reducing distance again"
    );

    Serial.println(
      "####################################"
    );


    // IMPORTANT:
    // Do not start a new session from
    // this same re-arm packet.

    return;
  }


  // ===================================================
  // START NEW AMBULANCE SESSION
  // ===================================================

  if (systemArmed &&
      !ambulanceSession &&
      authenticated &&
      emergencyActive &&
      ambulanceDistance <=
      DETECTION_DISTANCE) {


    ambulanceSession =
      true;


    movingAway =
      false;


    minimumDistanceSeen =
      ambulanceDistance;


    Serial.println();

    Serial.println(
      "************************************"
    );

    Serial.println(
      "NEW AMBULANCE SESSION STARTED"
    );

    Serial.print(
      "Distance = "
    );

    Serial.print(
      ambulanceDistance,
      1
    );

    Serial.println(" m");


    Serial.println(
      "Authenticated = YES"
    );

    Serial.println(
      "Approach Road = A"
    );

    Serial.println(
      "************************************"
    );
  }


  // ===================================================
  // TRACK MINIMUM DISTANCE
  // ===================================================

  if (ambulanceSession &&
      ambulanceDistance <
      minimumDistanceSeen) {


    minimumDistanceSeen =
      ambulanceDistance;
  }


  // ===================================================
  // DETECT DIRECTION REVERSAL
  // ===================================================

  if (ambulanceSession &&
      !movingAway &&
      approachTrend == -1 &&
      ambulanceDistance >
      minimumDistanceSeen +
      REVERSAL_CONFIRM_DISTANCE) {


    movingAway =
      true;


    Serial.println();

    Serial.println(
      "************************************"
    );

    Serial.println(
      "DIRECTION REVERSAL DETECTED"
    );


    Serial.print(
      "Minimum Distance = "
    );

    Serial.print(
      minimumDistanceSeen,
      1
    );

    Serial.println(" m");


    Serial.print(
      "Current Distance = "
    );

    Serial.print(
      ambulanceDistance,
      1
    );

    Serial.println(" m");


    Serial.println(
      "AMBULANCE = MOVING AWAY"
    );

    Serial.println(
      "************************************"
    );
  }
}


// =====================================================
// GET AI NAME
// =====================================================

const char* getAIName() {


  if (aiDecision ==
      AI_WAIT) {


    return "WAIT";
  }


  if (aiDecision ==
      AI_PREPARE) {


    return "PREPARE";
  }


  return "PRIORITY";
}


// =====================================================
// GET TREND NAME
// =====================================================

const char* getTrendName() {


  if (approachTrend == 1) {

    return "APPROACHING";
  }


  if (approachTrend == -1) {

    return "MOVING_AWAY";
  }


  return "STABLE";
}


// =====================================================
// GET JUNCTION STATE NAME
// =====================================================

const char* getJunctionStateName() {


  if (junctionState ==
      STATE_NORMAL) {


    return "NORMAL";
  }


  if (junctionState ==
      STATE_PREPARE) {


    return "PREPARE";
  }


  if (junctionState ==
      STATE_ALL_RED) {


    return "ALL_RED";
  }


  if (junctionState ==
      STATE_A_AMBER) {


    return "PRIORITY_TRANSITION";
  }


  if (junctionState ==
      STATE_PRIORITY) {


    return "PRIORITY";
  }


  if (junctionState ==
      STATE_EXIT_AMBER) {


    return "EXIT";
  }


  return "EXIT";
}


// =====================================================
// DASHBOARD TELEMETRY
// =====================================================

void sendDashboardTelemetry() {


  if (millis() -
      lastTelemetry <
      TELEMETRY_INTERVAL) {


    return;
  }


  lastTelemetry =
    millis();


  // ===================================================
  // FORMAT
  //
  // NAVDATA,
  // distance,
  // speed,
  // trend,
  // AI,
  // junction,
  // authenticated,
  // emergency,
  // ambulanceID,
  // armed,
  // movingAway
  // ===================================================


  Serial.print(
    "NAVDATA,"
  );


  Serial.print(
    ambulanceDistance,
    1
  );


  Serial.print(",");


  Serial.print(
    ambulanceSpeed,
    1
  );


  Serial.print(",");


  Serial.print(
    getTrendName()
  );


  Serial.print(",");


  Serial.print(
    getAIName()
  );


  Serial.print(",");


  Serial.print(
    getJunctionStateName()
  );


  Serial.print(",");


  Serial.print(
    authenticated ? 1 : 0
  );


  Serial.print(",");


  Serial.print(
    emergencyActive ? 1 : 0
  );


  Serial.print(",");


  Serial.print(
    ambulanceID
  );


  Serial.print(",");


  Serial.print(
    systemArmed ? 1 : 0
  );


  Serial.print(",");


  Serial.println(
    movingAway ? 1 : 0
  );
}


// =====================================================
// ESP-NOW RECEIVE CALLBACK
// =====================================================

void onDataReceive(
  const esp_now_recv_info_t *info,
  const uint8_t *incomingData,
  int len
) {


  if (len !=
      sizeof(AmbulancePacket)) {


    return;
  }


  memcpy(

    &receivedData,

    incomingData,

    sizeof(receivedData)

  );


  receivedData.authKey[9] =
    '\0';


  // ===================================================
  // AUTHENTICATION
  // ===================================================

  if (strcmp(

        receivedData.authKey,

        VALID_AUTH_KEY

      ) != 0) {


    authenticated =
      false;


    return;
  }


  authenticated =
    true;


  ambulanceID =
    receivedData.ambulanceID;


  emergencyActive =
    receivedData.emergency;


  ambulanceSpeed =
    receivedData.speed;


  // Calculate trend using new distance

  calculateTrend(
    receivedData.distance
  );


  ambulanceDistance =
    receivedData.distance;


  newPacketAvailable =
    true;
}


// =====================================================
// SETUP
// =====================================================

void setup() {


  Serial.begin(
    115200
  );


  delay(1000);


  // ===================================================
  // ROAD A
  // ===================================================

  pinMode(
    A_RED,
    OUTPUT
  );

  pinMode(
    A_AMBER,
    OUTPUT
  );

  pinMode(
    A_GREEN,
    OUTPUT
  );


  // ===================================================
  // ROAD B
  // ===================================================

  pinMode(
    B_RED,
    OUTPUT
  );

  pinMode(
    B_AMBER,
    OUTPUT
  );

  pinMode(
    B_GREEN,
    OUTPUT
  );


  // ===================================================
  // ROAD C
  // ===================================================

  pinMode(
    C_RED,
    OUTPUT
  );

  pinMode(
    C_AMBER,
    OUTPUT
  );

  pinMode(
    C_GREEN,
    OUTPUT
  );


  // ===================================================
  // ROAD D
  // ===================================================

  pinMode(
    D_RED,
    OUTPUT
  );

  pinMode(
    D_AMBER,
    OUTPUT
  );

  pinMode(
    D_GREEN,
    OUTPUT
  );


  // ===================================================
  // BUZZER
  // ===================================================

  pinMode(
    BUZZER,
    OUTPUT
  );


  buzzerOff();


  showAllRed();


  // ===================================================
  // NORMAL TRAFFIC INITIAL STATE
  // ===================================================

  normalRoad =
    0;


  normalPhase =
    NORMAL_RED;


  normalTimer =
    millis();


  // ===================================================
  // FIRST RUN IS ARMED
  // ===================================================

  systemArmed =
    true;


  ambulanceSession =
    false;


  movingAway =
    false;


  // ===================================================
  // STARTUP INFORMATION
  // ===================================================

  Serial.println();

  Serial.println(
    "===================================="
  );

  Serial.println(
    "NAV-AID FINALS JUNCTION"
  );

  Serial.println(
    "REPEATABLE DEMO VERSION"
  );

  Serial.println(
    "===================================="
  );


  Serial.println(
    "Normal cycle:"
  );

  Serial.println(
    "RED   = 5 sec"
  );

  Serial.println(
    "AMBER = 2 sec"
  );

  Serial.println(
    "GREEN = 5 sec"
  );


  Serial.println();


  Serial.println(
    "Ambulance:"
  );

  Serial.println(
    "<=800m : Session"
  );

  Serial.println(
    "<=500m : PREPARE"
  );

  Serial.println(
    "<=250m : PRIORITY"
  );

  Serial.println(
    "Reverse + >300m : NORMAL"
  );


  Serial.println();


  Serial.println(
    "After each run:"
  );

  Serial.println(
    "Return pot >=750m"
  );

  Serial.println(
    "to RE-ARM system"
  );


  Serial.println(
    "===================================="
  );


  // ===================================================
  // MISSMINUTES
  // ===================================================

  Serial.println(
    "Initializing MissMinutes..."
  );


  if (!modelInit(

        MissMinutes_model,

        tensorArena,

        TENSOR_ARENA_SIZE

      )) {


    Serial.println(
      "MISSMINUTES INIT FAILED"
    );


    while (1) {

      delay(1000);
    }
  }


  Serial.println(
    "MissMinutes READY"
  );


  // ===================================================
  // ESP-NOW
  // ===================================================

  WiFi.mode(
    WIFI_STA
  );


  delay(100);


  Serial.print(
    "Junction MAC: "
  );


  Serial.println(
    WiFi.macAddress()
  );


  if (esp_now_init() !=
      ESP_OK) {


    Serial.println(
      "ESP-NOW INIT FAILED"
    );


    while (1) {

      delay(1000);
    }
  }


  esp_now_register_recv_cb(
    onDataReceive
  );


  Serial.println(
    "ESP-NOW READY"
  );


  Serial.println();

  Serial.println(
    "SYSTEM ARMED"
  );

  Serial.println(
    "READY FOR FIRST AMBULANCE"
  );

  Serial.println();
}


// =====================================================
// LOOP
// =====================================================

void loop() {


  // Process incoming ambulance data

  processAmbulanceData();


  // Run physical traffic controller

  runJunction();


  // Send dashboard data

  sendDashboardTelemetry();


  delay(10);
}