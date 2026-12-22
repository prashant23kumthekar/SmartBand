import 'dart:typed_data';

import 'package:smartband_companion/ota/protocol.dart';

/// Band record layer (plan ch. 7, 13 `record_decoder`, 28, 39).
///
/// Wire format, little-endian, versioned (plan ch. 7 `rec_hdr_t`):
///   type u8 | ver u8 | len u16 | seq u32 | utc_s u32 | payload[len] | crc16 u16
/// `seq` is monotonic and never reused; the phone de-duplicates by
/// (device_id, seq). CRC is CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) over header+payload, matching firmware store_log + spec/band_records.yaml
/// (CRC-16/XMODEM), the same function the OTA path already uses, so the
/// record and DFU paths cannot drift apart.
///
/// Payload layouts below are the packed form of the plan's key fields
/// (ch. 7 table, ch. 21.1 `minute_stats_t`, ch. 39 additions). They are the
/// mobile side of `spec/band_records.yaml`; when that spec lands, generate
/// this file from it instead of editing by hand.

/// Record type codes (plan ch. 7 + ch. 39 types 0x07-0x0D).
abstract final class RecordType {
  static const minuteStats = 0x01;
  static const sleepEpoch = 0x02;
  static const workoutSummary = 0x03;
  static const event = 0x04;
  static const spotSpo2 = 0x05;
  static const rawChunk = 0x06;
  static const vascularSummary = 0x07;
  static const rhythmEvent = 0x08;
  static const fitEvent = 0x09;
  static const lightHourly = 0x0a;
  static const skinTemp = 0x0b;
  static const breathSummary = 0x0c;
  static const rawPpgV2 = 0x0d;
  static const gap = 0x0e;
}

const recordHeaderBytes = 12;
const recordCrcBytes = 2;

/// Sanity cap so a corrupt length cannot make the decoder wait forever for
/// bytes that will never arrive. Raw chunks are the largest legitimate
/// payload and stay well under this.
const maxRecordPayloadBytes = 64 * 1024;

class RecordFormatException implements Exception {
  RecordFormatException(this.message, {this.seq});

  final String message;

  /// Seq from the header when it could be read (e.g. on CRC failure), so the
  /// sync engine can ask for a retransmit from the last good seq.
  final int? seq;

  @override
  String toString() => 'RecordFormatException: $message';
}

/// Activity classes (plan ch. 21.1 `act_class_t`).
enum ActivityClass { unknown, still, walk, run, cycle, stairs }

/// Event codes carried by EVENT records (plan ch. 7: fall, alarm fired,
/// charge start/stop, reboot reason, fault; ch. 8: data_loss).
enum BandEventCode {
  unknown(0),
  fall(1),
  alarmFired(2),
  chargeStart(3),
  chargeStop(4),
  reboot(5),
  fault(6),
  dataLoss(7);

  const BandEventCode(this.wire);

  final int wire;

  static BandEventCode fromWire(int value) => BandEventCode.values.firstWhere(
        (code) => code.wire == value,
        orElse: () => BandEventCode.unknown,
      );
}

sealed class BandRecord {
  const BandRecord({
    required this.type,
    required this.version,
    required this.seq,
    required this.utcSeconds,
    required this.payload,
  });

  final int type;
  final int version;
  final int seq;
  final int utcSeconds;
  final Uint8List payload;

  DateTime get timeUtc =>
      DateTime.fromMillisecondsSinceEpoch(utcSeconds * 1000, isUtc: true);

  int get wireBytes => recordHeaderBytes + payload.length + recordCrcBytes;
}

/// MINUTE_STATS (0x01). v1 is 16 payload bytes; v2 (plan ch. 39) appends
/// pi_x10, fit (2 bits) and prox_pct for 19 bytes. Older readers keep
/// working because the header carries the version.
/// Layout: hr_avg, hr_min, hr_max, sqi_pct (u8 x4), steps_delta u16,
/// activity_class u8, kcal_x10 u16, wear_pct u8, rmssd_ms u16, spo2 u8,
/// resp_x10 u16, battery_pct u8 [, pi_x10, fit, prox_pct u8 x3].
class MinuteRecord extends BandRecord {
  const MinuteRecord({
    required super.version,
    required super.seq,
    required super.utcSeconds,
    required super.payload,
    required this.hrAvg,
    required this.hrMin,
    required this.hrMax,
    required this.sqiPct,
    required this.stepsDelta,
    required this.activityClass,
    required this.kcalX10,
    required this.wearPct,
    required this.rmssdMs,
    required this.spo2Raw,
    required this.respX10,
    required this.batteryPct,
    this.piX10,
    this.fit,
    this.proxPct,
  }) : super(type: RecordType.minuteStats);

  final int hrAvg;
  final int hrMin;
  final int hrMax;

  /// Signal-quality index for the minute, 0-100.
  final int sqiPct;
  final int stepsDelta;
  final ActivityClass activityClass;
  final int kcalX10;
  final int wearPct;

  /// 0 = no valid HRV window this minute.
  final int rmssdMs;

  /// 0xFF = invalid (plan ch. 7).
  final int spo2Raw;

  /// Respiration x10 breaths/min; 0 = invalid.
  final int respX10;
  final int batteryPct;

  /// v2 only: perfusion index x10, fit status (2 bits), proximity %.
  final int? piX10;
  final int? fit;
  final int? proxPct;

  int? get heartRate => hrAvg == 0 ? null : hrAvg;
  int? get spo2 => spo2Raw == 0xff ? null : spo2Raw;
  double? get respirationRate => respX10 == 0 ? null : respX10 / 10.0;
  double get kcal => kcalX10 / 10.0;
  bool get worn => wearPct > 0;
}

/// SLEEP_EPOCH (0x02): 30 s features. Deliberately carries no stage: staging
/// is an app-side model (plan ch. 13) and is gated in the domain layer.
class SleepEpochRecord extends BandRecord {
  const SleepEpochRecord({
    required super.version,
    required super.seq,
    required super.utcSeconds,
    required super.payload,
    required this.activityCount,
    required this.hr,
    required this.rmssdMs,
    required this.respX10,
    required this.wearPct,
  }) : super(type: RecordType.sleepEpoch);

  final int activityCount;
  final int hr;
  final int rmssdMs;
  final int respX10;
  final int wearPct;
}

/// EVENT (0x04): code u8, arg u32, arg2 u32. `arg` is code-specific
/// (reboot/fault reason, ...). Data-loss events decode as [GapRecord].
class EventRecord extends BandRecord {
  const EventRecord({
    required super.version,
    required super.seq,
    required super.utcSeconds,
    required super.payload,
    required this.code,
    required this.arg,
    required this.arg2,
  }) : super(type: RecordType.event);

  final BandEventCode code;
  final int arg;
  final int arg2;
}

/// A range of seqs the band dropped before they could sync (plan ch. 8:
/// oldest sector dropped, EVENT(data_loss) written). Also synthesised by
/// the sync engine when a seq jump is confirmed unrecoverable, so history
/// shows an explicit gap instead of silently joining across it.
class GapRecord extends BandRecord {
  const GapRecord({
    required super.version,
    required super.seq,
    required super.utcSeconds,
    required super.payload,
    required this.firstLostSeq,
    required this.lastLostSeq,
  }) : super(type: RecordType.event);

  /// Synthesised gap with no wire payload (seq = last lost seq, so ordering
  /// and de-duplication by (device_id, seq) still work).
  factory GapRecord.synthesised({
    required int firstLostSeq,
    required int lastLostSeq,
    required int utcSeconds,
  }) {
    return GapRecord(
      version: 1,
      seq: lastLostSeq,
      utcSeconds: utcSeconds,
      payload: Uint8List(0),
      firstLostSeq: firstLostSeq,
      lastLostSeq: lastLostSeq,
    );
  }

  final int firstLostSeq;
  final int lastLostSeq;

  int get lostCount => lastLostSeq - firstLostSeq + 1;

  bool covers(int seq) => seq >= firstLostSeq && seq <= lastLostSeq;
}

/// SPOT_SPO2 (0x05): spo2, pulse rate, perfusion index x10, quality.
class SpotSpo2Record extends BandRecord {
  const SpotSpo2Record({
    required super.version,
    required super.seq,
    required super.utcSeconds,
    required super.payload,
    required this.spo2Raw,
    required this.pulseRate,
    required this.piX10,
    required this.quality,
  }) : super(type: RecordType.spotSpo2);

  final int spo2Raw;
  final int pulseRate;
  final int piX10;
  final int quality;

  int? get spo2 => spo2Raw == 0xff ? null : spo2Raw;
}

/// Any record type this build does not decode yet (workout summaries, raw
/// chunks, ch. 39 types 0x07-0x0D, future types). Payload is preserved
/// verbatim so it can be stored, de-duplicated and uploaded, and decoded
/// later without re-syncing from the band.
class UnknownRecord extends BandRecord {
  const UnknownRecord({
    required super.type,
    required super.version,
    required super.seq,
    required super.utcSeconds,
    required super.payload,
  });
}

int _u16(Uint8List b, int o) => b[o] | (b[o + 1] << 8);
int _u32(Uint8List b, int o) =>
    b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24);

void _requirePayload(int type, int version, Uint8List payload, int min) {
  if (payload.length < min) {
    throw RecordFormatException(
      'type 0x${type.toRadixString(16)} v$version payload '
      '${payload.length}B < ${min}B',
    );
  }
}

BandRecord _decodePayload(
  int type,
  int version,
  int seq,
  int utcSeconds,
  Uint8List payload,
) {
  switch (type) {
    case RecordType.minuteStats:
      _requirePayload(type, version, payload, 16);
      final v2 = version >= 2 && payload.length >= 19;
      final cls = payload[6];
      return MinuteRecord(
        version: version,
        seq: seq,
        utcSeconds: utcSeconds,
        payload: payload,
        hrAvg: payload[0],
        hrMin: payload[1],
        hrMax: payload[2],
        sqiPct: payload[3],
        stepsDelta: _u16(payload, 4),
        activityClass: cls < ActivityClass.values.length
            ? ActivityClass.values[cls]
            : ActivityClass.unknown,
        kcalX10: _u16(payload, 7),
        wearPct: payload[9],
        rmssdMs: _u16(payload, 10),
        spo2Raw: payload[12],
        respX10: _u16(payload, 13),
        batteryPct: payload[15],
        piX10: v2 ? payload[16] : null,
        fit: v2 ? payload[17] & 0x03 : null,
        proxPct: v2 ? payload[18] : null,
      );
    case RecordType.sleepEpoch:
      // spec/band_records.yaml SLEEP_EPOCH v1 10B: stage,conf,act_count
      // u16,hr,rmssd_ms u16,wear,reserved u16 (stage not surfaced: gated)
      _requirePayload(type, version, payload, 10);
      return SleepEpochRecord(
        version: version,
        seq: seq,
        utcSeconds: utcSeconds,
        payload: payload,
        activityCount: _u16(payload, 2),
        hr: payload[4],
        rmssdMs: _u16(payload, 5),
        respX10: 0,
        wearPct: payload[7] != 0 ? 100 : 0,
      );
    case RecordType.event:
      // spec EVENT v1 14B: code u16, arg u32, t_us u64
      _requirePayload(type, version, payload, 14);
      final code = BandEventCode.fromWire(_u16(payload, 0));
      final arg = _u32(payload, 2);
      final arg2 = _u32(payload, 6);
      if (code == BandEventCode.dataLoss) {
        return GapRecord(
          version: version,
          seq: seq,
          utcSeconds: utcSeconds,
          payload: payload,
          firstLostSeq: arg,
          lastLostSeq: arg2,
        );
      }
      return EventRecord(
        version: version,
        seq: seq,
        utcSeconds: utcSeconds,
        payload: payload,
        code: code,
        arg: arg,
        arg2: arg2,
      );
    case RecordType.gap:
      // spec GAP v1 13B: from_seq,to_seq,dropped u32 x3, reason u8
      _requirePayload(type, version, payload, 13);
      return GapRecord(
        version: version,
        seq: seq,
        utcSeconds: utcSeconds,
        payload: payload,
        firstLostSeq: _u32(payload, 0),
        lastLostSeq: _u32(payload, 4),
      );
    case RecordType.spotSpo2:
      _requirePayload(type, version, payload, 4);
      return SpotSpo2Record(
        version: version,
        seq: seq,
        utcSeconds: utcSeconds,
        payload: payload,
        spo2Raw: payload[0],
        pulseRate: payload[1],
        piX10: payload[2],
        quality: payload[3],
      );
    default:
      return UnknownRecord(
        type: type,
        version: version,
        seq: seq,
        utcSeconds: utcSeconds,
        payload: payload,
      );
  }
}

/// Result of decoding one record from the head of a buffer.
class DecodedRecord {
  const DecodedRecord(this.record, this.bytesConsumed);

  final BandRecord record;
  final int bytesConsumed;
}

/// Decode one record at [offset]. Returns null when the buffer does not yet
/// hold a complete record (sync chunks may split records arbitrarily);
/// throws [RecordFormatException] on a bad CRC or implausible length, which
/// the caller answers with a retransmit request, never by skipping bytes.
DecodedRecord? tryDecodeRecord(Uint8List bytes, [int offset = 0]) {
  final available = bytes.length - offset;
  if (available < recordHeaderBytes) return null;
  final type = bytes[offset];
  final version = bytes[offset + 1];
  final len = _u16(bytes, offset + 2);
  final seq = _u32(bytes, offset + 4);
  final utcSeconds = _u32(bytes, offset + 8);
  if (len > maxRecordPayloadBytes) {
    throw RecordFormatException('implausible payload length $len', seq: seq);
  }
  final total = recordHeaderBytes + len + recordCrcBytes;
  if (available < total) return null;
  final crcOffset = offset + recordHeaderBytes + len;
  final expected = _u16(bytes, crcOffset);
  final actual = crc16ItuT(bytes.sublist(offset, crcOffset), seed: 0xFFFF);
  if (actual != expected) {
    throw RecordFormatException(
      'crc16 mismatch for seq $seq: '
      'got 0x${actual.toRadixString(16)}, want 0x${expected.toRadixString(16)}',
      seq: seq,
    );
  }
  final payload = Uint8List.fromList(
    bytes.sublist(offset + recordHeaderBytes, crcOffset),
  );
  return DecodedRecord(
    _decodePayload(type, version, seq, utcSeconds, payload),
    total,
  );
}

/// Decode a buffer of concatenated records. Throws on trailing partial
/// bytes: a sync chunk boundary must be handled by buffering (see
/// sync_engine), not by silently dropping the tail.
List<BandRecord> decodeRecords(Uint8List bytes) {
  final records = <BandRecord>[];
  var offset = 0;
  while (offset < bytes.length) {
    final decoded = tryDecodeRecord(bytes, offset);
    if (decoded == null) {
      throw RecordFormatException(
        'truncated record at offset $offset '
        '(${bytes.length - offset}B left)',
      );
    }
    records.add(decoded.record);
    offset += decoded.bytesConsumed;
  }
  return records;
}

/// Encode one record. Used by tests and by any future phone-to-band record
/// path; firmware is the normal producer.
Uint8List encodeRecord({
  required int type,
  required int version,
  required int seq,
  required int utcSeconds,
  required List<int> payload,
}) {
  final out = Uint8List(recordHeaderBytes + payload.length + recordCrcBytes);
  out[0] = type & 0xff;
  out[1] = version & 0xff;
  out[2] = payload.length & 0xff;
  out[3] = (payload.length >> 8) & 0xff;
  for (var i = 0; i < 4; i++) {
    out[4 + i] = (seq >> (8 * i)) & 0xff;
    out[8 + i] = (utcSeconds >> (8 * i)) & 0xff;
  }
  out.setRange(recordHeaderBytes, recordHeaderBytes + payload.length, payload);
  final crc = crc16ItuT(out.sublist(0, recordHeaderBytes + payload.length), seed: 0xFFFF);
  out[out.length - 2] = crc & 0xff;
  out[out.length - 1] = (crc >> 8) & 0xff;
  return out;
}
