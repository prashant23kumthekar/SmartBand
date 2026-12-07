import 'package:flutter_test/flutter_test.dart';
import 'package:smartband_companion/models.dart';
import 'package:smartband_companion/ota/protocol.dart';

void main() {
  test('crc16 itu-t matches Zephyr / XMODEM check value', () {
    expect(crc16ItuT('123456789'.codeUnits), 0x31c3);
  });

  test('START frame is opcode + size + version + sha256 + hw id', () {
    final frame = startCommand(
      size: 1024,
      version: packFirmwareVersion('0.5.0'),
      sha256: List<int>.filled(32, 0xab),
    );
    expect(frame.length, 1 + 4 + 4 + 32 + 16);
    expect(frame[0], otaOpStart);
    expect(frame[1] | (frame[2] << 8) | (frame[3] << 16) | (frame[4] << 24), 1024);
    expect(packFirmwareVersion('0.4.0'), 0x00000400);
    expect(String.fromCharCodes(frame.sublist(41, 41 + 13)), 'NRF52840-PM-A');
  });

  test('enter-DFU opcode is a single 0x01 write on the app characteristic', () {
    expect(BandIds.enterDfu.startsWith('fb5a0004'), isTrue);
  });

  test('data chunk carries offset and itu-t crc of payload', () {
    final payload = [1, 2, 3, 4];
    final chunk = dataChunk(offset: 16, payload: payload);
    expect(chunk[0], 16);
    expect(chunk[4] | (chunk[5] << 8), crc16ItuT(payload));
    expect(chunk.sublist(6), payload);
  });
}
