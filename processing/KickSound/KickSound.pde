import processing.serial.*;
import processing.sound.*;

final int BAUD_RATE = 115200;
final int SERIAL_PORT_INDEX = 5;

Serial esp32;
SoundFile kick;

void setup() {
  size(480, 160);

  String[] ports = Serial.list();
  println("Available serial ports:");
  printArray(ports);

  if (ports.length == 0) {
    throw new RuntimeException("No serial ports found. Connect the ESP32 and restart.");
  }
  if (SERIAL_PORT_INDEX < 0 || SERIAL_PORT_INDEX >= ports.length) {
    throw new RuntimeException("Set SERIAL_PORT_INDEX to a valid port listed in the console.");
  }

  kick = new SoundFile(this, "Kick.wav");
  esp32 = new Serial(this, ports[SERIAL_PORT_INDEX], BAUD_RATE);
  esp32.bufferUntil('\n');

  println("Listening for KICK on " + ports[SERIAL_PORT_INDEX]);
}

void draw() {
  background(28);
  fill(255);
  textAlign(CENTER, CENTER);
  textSize(20);
  text("Listening for ESP32 kicks", width / 2, height / 2);
}

void serialEvent(Serial port) {
  String message = port.readStringUntil('\n');
  if (message == null || !message.trim().equals("KICK")) {
    return;
  }

  kick.stop();
  kick.cue(0);
  kick.play();
}
