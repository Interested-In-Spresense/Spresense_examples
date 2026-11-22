import processing.serial.*;
import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.awt.image.BufferedImage;
import javax.imageio.ImageIO;

final String SERIAL_PORTNAME = "/dev/ttyACM0";
final int SERIAL_BAUDRATE = 921600;
final int MAX_JPEG_SIZE = 512 * 1024;
final int RECEIVE_TIMEOUT_MS = 5000;
final byte[] SYNC = { 'S', 'P', 'R', 'S' };
final byte[] END = { 'E', 'N', 'D', '\n' };

Serial port;
PImage frame;
byte[] chunk = new byte[16384];
byte[] jpeg;
int state = 0;
int matched = 0;
int lengthBytes = 0;
int jpegSize = 0;
int received = 0;
int endBytes = 0;
int lastByteTime = 0;
int frameCount = 0;

void setup() {
  size(1280, 720);
  frameRate(60);
  println("Serial ports:");
  printArray(Serial.list());
  String portName = args != null && args.length > 0
    ? args[0] : SERIAL_PORTNAME;
  println("Opening serial port: " + portName);
  port = new Serial(this, portName, SERIAL_BAUDRATE);
  port.setDTR(true);
  surface.setTitle("Spresense LiveCamera - waiting for JPEG");
}

void draw() {
  if ((state != 0 || matched != 0) &&
      millis() - lastByteTime > RECEIVE_TIMEOUT_MS) {
    println("Receive timeout; searching for next frame");
    resetReceiver();
  }

  int started = millis();
  while (port.available() > 0 && millis() - started < 20) {
    int count = port.readBytes(chunk);
    for (int i = 0; i < count; i++) {
      consumeByte(chunk[i] & 0xff);
    }
    lastByteTime = millis();
  }

  background(0);
  if (frame != null) {
    float scale = min((float)width / frame.width,
                      (float)height / frame.height);
    float w = frame.width * scale;
    float h = frame.height * scale;
    image(frame, (width - w) / 2, (height - h) / 2, w, h);
  }
}

void resetReceiver() {
  state = 0;
  matched = 0;
  lengthBytes = 0;
  jpegSize = 0;
  received = 0;
  endBytes = 0;
  jpeg = null;
}

void consumeByte(int value) {
  if (state == 0) {
    if (value == (SYNC[matched] & 0xff)) {
      matched++;
      if (matched == SYNC.length) {
        state = 1;
        matched = 0;
      }
    } else {
      matched = value == (SYNC[0] & 0xff) ? 1 : 0;
    }
  } else if (state == 1) {
    jpegSize = (jpegSize << 8) | value;
    lengthBytes++;
    if (lengthBytes == 4) {
      if (jpegSize < 4 || jpegSize > MAX_JPEG_SIZE) {
        println("Invalid JPEG size: " + jpegSize);
        resetReceiver();
      } else {
        jpeg = new byte[jpegSize];
        state = 2;
      }
    }
  } else if (state == 2) {
    jpeg[received++] = (byte)value;
    if (received == jpegSize) {
      state = 3;
    }
  } else {
    if (value != (END[endBytes] & 0xff)) {
      println("Invalid frame trailer; searching for next frame");
      resetReceiver();
      consumeByte(value);
      return;
    }
    endBytes++;
    if (endBytes == END.length) {
      showJpeg();
      resetReceiver();
    }
  }
}

void showJpeg() {
  try {
    BufferedImage decoded = ImageIO.read(new ByteArrayInputStream(jpeg));
    if (decoded == null) {
      println("JPEG decoder rejected frame");
      return;
    }
    frame = createImage(decoded.getWidth(), decoded.getHeight(), RGB);
    frame.loadPixels();
    decoded.getRGB(0, 0, frame.width, frame.height,
                   frame.pixels, 0, frame.width);
    frame.updatePixels();
    frameCount++;
    surface.setTitle("Spresense LiveCamera - " + frame.width + "x" +
                     frame.height + " - frame " + frameCount);
  } catch (IOException error) {
    println("JPEG decode failed: " + error.getMessage());
  }
}
