import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:smartband_companion/models.dart';

const otaOpStart = 0x01;
const otaOpAbort = 0x02;
const otaOpValidate = 0x03;
const otaOpActivate = 0x04;

const otaHwIdBytes = 16;

/// Zephyr `crc16_itu_t(0, …)` / CRC-16/XMODEM. Check value for "123456789" is 0x31c3.
int crc16ItuT(List<int> data, {int seed = 0}) {
  var value = seed & 0xffff;
  for (final byte in data) {
    value = ((value >> 8) | (value << 8)) & 0xffff;
    value ^= byte & 0xff;
    value ^= (value & 0xff) >> 4;
    value ^= (value << 12) & 0xffff;
    value ^= ((value & 0xff) << 5) & 0xffff;
    value &= 0xffff;
  }
  return value;
}

int packFirmwareVersion(String semver) {
  final parts = semver.split('.');
  int n(int i) => i < parts.length ? int.tryParse(parts[i]) ?? 0 : 0;
  return ((n(0) & 0xff) << 16) | ((n(1) & 0xff) << 8) | (n(2) & 0xff);
}

Uint8List paddedHwId([String hwId = BandIds.hwId]) {
  final out = Uint8List(otaHwIdBytes);
  final bytes = hwId.codeUnits;
  final n = bytes.length < otaHwIdBytes ? bytes.length : otaHwIdBytes;
  out.setRange(0, n, bytes);
  return out;
}

Uint8List startCommand({
  required int size,
  required int version,
  required List<int> sha256,
  String hwId = BandIds.hwId,
}) {
  if (sha256.length != 32) {
    throw ArgumentError('SHA-256 must be 32 bytes');
  }
  final out = BytesBuilder();
  out.addByte(otaOpStart);
  out.add(_le32(size));
  out.add(_le32(version));
  out.add(sha256);
  out.add(paddedHwId(hwId));
  return out.toBytes();
}

Uint8List dataChunk({required int offset, required List<int> payload}) {
  final crc = crc16ItuT(payload);
  final out = BytesBuilder();
  out.add(_le32(offset));
  out.add(_le16(crc));
  out.add(payload);
  return out.toBytes();
}

List<int> sha256Bytes(List<int> image) => sha256.convert(image).bytes;

String sha256Hex(List<int> image) => sha256.convert(image).toString();

Uint8List _le16(int value) =>
    Uint8List.fromList([value & 0xff, (value >> 8) & 0xff]);

Uint8List _le32(int value) => Uint8List.fromList([
      value & 0xff,
      (value >> 8) & 0xff,
      (value >> 16) & 0xff,
      (value >> 24) & 0xff,
    ]);
