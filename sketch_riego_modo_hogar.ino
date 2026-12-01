/*
  MACETERO DE AUTORREGADÍO - Arduino Uno
  MODO HOGAR: mide cada 5 min y riega por pulsos (uso normal, con la planta instalada)
  ---------------------------------------
  Idea general:
  1. Cada cierto tiempo el Arduino mide la humedad de la tierra con el sensor.
  2. Convierte esa medida a un porcentaje (0% = seco, 100% = mojado).
  3. Si la humedad está baja, enciende la bomba por pulsos cortos,
     espera a que el agua llegue a la sonda y mide de nuevo.
  4. Si después de varios pulsos sigue seca, se detiene (protección).
  5. Los LEDs muestran el estado (se pueden conectar más adelante).
*/


// ============================================================
// BLOQUE 1: PINES
// Aquí definimos a qué pin del Arduino va cada componente.
// "const int" significa que el valor no cambia mientras corre el programa.
// ============================================================
const int PIN_SENSOR = A0;                // salida analógica (AO) de la placa del sensor
const int PIN_ALIMENTACION_SENSOR = 8;    // pin que da energía al sensor (solo al medir)
const int PIN_RELE = 7;                   // pin IN del relé (se activa con LOW)
const int LED_ROJO = 2;
const int LED_AMARILLO = 3;
const int LED_VERDE = 4;


// ============================================================
// BLOQUE 2: CALIBRACIÓN DEL SENSOR
// Son las lecturas que mediste. El sensor entrega un número entre 0 y 1023:
// un número ALTO significa tierra SECA y uno BAJO significa tierra MOJADA.
// ============================================================
const int VALOR_SECO = 796;      // lectura con la tierra seca DEL MACETERO (0% de humedad)
const int VALOR_MOJADO = 420;    // PROVISIONAL: medir en el macetero tras regar y esperar ~10 min


// ============================================================
// BLOQUE 3: PARÁMETROS DE RIEGO
// Aquí se ajusta el comportamiento sin tocar el resto del código.
// "unsigned long" y la letra UL se usan para tiempos grandes en milisegundos.
// (1000 ms = 1 segundo)
// ============================================================
const int UMBRAL_INICIO_RIEGO = 25;                    // si la humedad baja a 25% o menos, empieza a regar
const int UMBRAL_FIN_RIEGO = 40;                       // deja de regar cuando llega a 40% o más
const unsigned long TIEMPO_BOMBA = 3000;               // 3 s de bomba por cada pulso
const unsigned long ESPERA_TRAS_RIEGO = 180000UL;      // 3 min para que el agua llegue a la sonda
const unsigned long INTERVALO_MEDICION = 300000UL;     // 5 min entre una medición y la siguiente
const int MAX_PULSOS = 3;                              // máximo de pulsos seguidos (protección)


// ============================================================
// BLOQUE 4: LEER EL SENSOR
// Esta función enciende el sensor, toma 10 lecturas, las promedia
// y apaga el sensor. Devuelve un número entre 0 y 1023.
// ¿Por qué apagarlo? La sonda de dos puntas se corroe si pasa
// corriente todo el tiempo.
// ¿Por qué promediar? Una sola lectura puede saltar; el promedio es estable.
// ============================================================
int leerSensorADC() {
  digitalWrite(PIN_ALIMENTACION_SENSOR, HIGH);   // enciende el sensor
  delay(100);                                    // espera 0,1 s a que se estabilice

  long suma = 0;                                 // aquí se acumulan las lecturas
  for (int i = 0; i < 10; i++) {                 // repite 10 veces
    suma += analogRead(PIN_SENSOR);              // lee el sensor y lo suma
    delay(10);                                   // pausa corta entre lecturas
  }

  digitalWrite(PIN_ALIMENTACION_SENSOR, LOW);    // apaga el sensor
  return suma / 10;                              // devuelve el promedio
}


// ============================================================
// BLOQUE 5: CONVERTIR A PORCENTAJE
// Convierte la lectura (ADC) en un porcentaje de humedad:
//   humedad = (seco - lectura) / (seco - mojado) * 100
// Ejemplo: lectura 714 -> (1008-714)/(1008-420)*100 = 50%
// "constrain" evita que el resultado salga de 0 a 100
// (por ejemplo, el sensor en agua puede dar más de 100%).
// ============================================================
int convertirAHumedad(int lecturaADC) {
  long humedad = (long)(VALOR_SECO - lecturaADC) * 100 / (VALOR_SECO - VALOR_MOJADO);
  return constrain(humedad, 0, 100);
}


// ============================================================
// BLOQUE 6: LEDS
// mostrarLed enciende UN solo LED y apaga los otros dos:
//   0 = rojo, 1 = amarillo, 2 = verde, -1 = todos apagados.
// mostrarEstado elige qué LED mostrar según la humedad.
// ============================================================
void mostrarLed(int cual) {
  digitalWrite(LED_ROJO, cual == 0);        // queda encendido solo si cual vale 0
  digitalWrite(LED_AMARILLO, cual == 1);    // queda encendido solo si cual vale 1
  digitalWrite(LED_VERDE, cual == 2);       // queda encendido solo si cual vale 2
}

void mostrarEstado(int humedad) {
  if (humedad <= UMBRAL_INICIO_RIEGO) mostrarLed(0);        // humedad baja  -> rojo
  else if (humedad >= UMBRAL_FIN_RIEGO) mostrarLed(2);      // humedad alta  -> verde
  else mostrarLed(1);                                       // intermedia    -> amarillo
}


// ============================================================
// BLOQUE 7: BOMBA Y ALERTA
// regarConLeds enciende la bomba durante TIEMPO_BOMBA y, mientras tanto,
// hace pasar los LEDs en secuencia rojo -> amarillo -> verde
// (cambia cada 250 ms; 3 s = 12 pasos). "paso % 3" da 0, 1, 2, 0, 1, 2...
// Recuerda: el relé se activa con LOW y se apaga con HIGH.
//
// alertaParpadeoRojo parpadea el LED rojo 5 veces para avisar de un problema.
// ============================================================
void regarConLeds() {
  digitalWrite(PIN_RELE, LOW);                    // bomba ENCENDIDA
  unsigned long inicio = millis();                // anota la hora de inicio
  int paso = 0;
  while (millis() - inicio < TIEMPO_BOMBA) {      // mientras no pasen los 3 s
    mostrarLed(paso % 3);                         // rojo, amarillo, verde, rojo...
    delay(250);
    paso++;
  }
  digitalWrite(PIN_RELE, HIGH);                   // bomba APAGADA
}

void alertaParpadeoRojo() {
  for (int i = 0; i < 5; i++) {
    mostrarLed(0);                                // rojo encendido
    delay(300);
    mostrarLed(-1);                               // todos apagados
    delay(300);
  }
}


// ============================================================
// BLOQUE 8: SETUP (se ejecuta UNA vez al encender)
// Prepara los pines y deja la bomba apagada.
// Se escribe HIGH en el pin del relé ANTES de ponerlo como salida,
// para que el relé no haga un clic al arrancar.
// ============================================================
void setup() {
  Serial.begin(9600);                         // activa el Monitor Serie para ver los datos

  digitalWrite(PIN_RELE, HIGH);               // relé apagado desde el inicio
  pinMode(PIN_RELE, OUTPUT);                  // el pin del relé es salida

  pinMode(PIN_ALIMENTACION_SENSOR, OUTPUT);   // pin que alimenta el sensor
  pinMode(LED_ROJO, OUTPUT);
  pinMode(LED_AMARILLO, OUTPUT);
  pinMode(LED_VERDE, OUTPUT);
}


// ============================================================
// BLOQUE 9: LOOP (se repite para siempre)
// Es el "cerebro": mide, decide y riega.
// ============================================================
void loop() {

  // --- 9.1 Medir y mostrar ---
  int lecturaADC = leerSensorADC();            // lectura promedio del sensor
  int humedad = convertirAHumedad(lecturaADC); // la convierte a porcentaje
  mostrarEstado(humedad);                      // enciende el LED que corresponde

  Serial.print("ADC: ");
  Serial.print(lecturaADC);
  Serial.print(" | Humedad: ");
  Serial.print(humedad);
  Serial.println("%");

  // --- 9.2 ¿Hay que regar? ---
  if (humedad <= UMBRAL_INICIO_RIEGO) {        // tierra seca: empieza el riego
    int pulsos = 0;                            // cuenta cuántos pulsos lleva

    // Riega mientras no llegue a 40% y no pase el máximo de pulsos
    while (humedad < UMBRAL_FIN_RIEGO && pulsos < MAX_PULSOS) {
      Serial.println("Regando...");
      regarConLeds();                          // pulso de bomba de 3 s
      pulsos++;

      mostrarEstado(humedad);
      delay(ESPERA_TRAS_RIEGO);                // espera 3 min a que el agua llegue a la sonda

      lecturaADC = leerSensorADC();            // vuelve a medir
      humedad = convertirAHumedad(lecturaADC);
      mostrarEstado(humedad);

      Serial.print("Tras pulso ");
      Serial.print(pulsos);
      Serial.print(": ");
      Serial.print(humedad);
      Serial.println("%");
    }

    // --- 9.3 Protección: si tras los pulsos sigue seca, algo falla ---
    if (humedad < UMBRAL_FIN_RIEGO) {
      Serial.println("Máximo de pulsos: revisar depósito y manguera");
      alertaParpadeoRojo();                    // alerta con LED rojo
      mostrarEstado(humedad);
    }
  }

  // --- 9.4 Esperar hasta la próxima medición ---
  delay(INTERVALO_MEDICION);                   // 5 min
}