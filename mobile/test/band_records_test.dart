import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:smartband_companion/data/band_records.dart';
import 'package:smartband_companion/ota/protocol.dart';

List<int> minutePayloadV1() => [
      72, 65, 90, 95, // hr avg/min/max, sqi
      0x2c, 0x01, // steps_delta 300
      2, // activity walk
      0x7b, 0x00, // kcal_x10 123
      100, // wear_pct
      42, 0, // rmssd_ms
      98, // spo2
      142, 0, // resp_x10
      78, // battery
    ];

void main() {
  test('crc16 matches the firmware crc16_itu_t check value', () {
    expect(crc16ItuT('123456789'.codeUnits), 0x31c3);
  });

  test('minute record v1 round-trips with plan fields', () {
    final bytes = encodeRecord(
      type: RecordType.minuteStats,
      version: 1,
      seq: 1001,
      utcSeconds: 1767225600,
      payload: minutePayloadV1(),
    );
    final record = decodeRecords(bytes).single as MinuteRecord;
    expect(record.seq, 1001);
    expect(record.heartRate, 72);
    expect(record.hrMin, 65);
    expect(record.hrMax, 90);
    expect(record.sqiPct, 95);
    expect(record.stepsDelta, 300);
    expect(record.activityClass, ActivityClass.walk);
    expect(record.kcal, 12.3);
    expect(record.wearPct, 100);
    expect(record.rmssdMs, 42);
    expect(record.spo2, 98);
    expect(record.respirationRate, 14.2);
    expect(record.batteryPct, 78);
    expect(record.piX10, isNull);
  });

  test('minute record v2 carries pi, fit and prox (plan ch. 39)', () {
    final bytes = encodeRecord(
      type: RecordType.minuteStats,
      version: 2,
      seq: 1002,
      utcSeconds: 1767225660,
      payload: [...minutePayloadV1(), 15, 0x02, 88],
    );
    final record = decodeRecords(bytes).single as MinuteRecord;
    expect(record.piX10, 15);
    expect(record.fit, 2);
    expect(record.proxPct, 88);
  });

  test('invalid sentinels decode as null, not as numbers', () {
    final payload = minutePayloadV1();
    payload[0] = 0; // hr invalid
    payload[12] = 0xff; // spo2 invalid
    payload[13] = 0;
    payload[14] = 0; // resp invalid
    final record = decodeRecords(encodeRecord(
      type: RecordType.minuteStats,
      version: 1,
      seq: 7,
      utcSeconds: 0,
      payload: payload,
    )).single as MinuteRecord;
    expect(record.heartRate, isNull);
    expect(record.spo2, isNull);
    expect(record.respirationRate, isNull);
  });

  test('event and data-loss gap records decode', () {
    // spec EVENT v1 14B: code u16, arg u32, t_us u64 (arg2 = t_us low)
    List<int> eventPayload(int code, int arg, int arg2) => [
          code & 0xff, (code >> 8) & 0xff,
          arg & 0xff, (arg >> 8) & 0xff, (arg >> 16) & 0xff, (arg >> 24) & 0xff,
          arg2 & 0xff, (arg2 >> 8) & 0xff, (arg2 >> 16) & 0xff,
          (arg2 >> 24) & 0xff, 0, 0, 0, 0,
        ];
    final fall = decodeRecords(encodeRecord(
      type: RecordType.event,
      version: 1,
      seq: 50,
      utcSeconds: 10,
      payload: eventPayload(BandEventCode.fall.wire, 1, 0),
    )).single as EventRecord;
    expect(fall.code, BandEventCode.fall);

    final gap = decodeRecords(encodeRecord(
      type: RecordType.event,
      version: 1,
      seq: 60,
      utcSeconds: 20,
      payload: eventPayload(BandEventCode.dataLoss.wire, 51, 59),
    )).single as GapRecord;
    expect(gap.firstLostSeq, 51);
    expect(gap.lastLostSeq, 59);
    expect(gap.lostCount, 9);
    expect(gap.covers(55), isTrue);
    expect(gap.covers(60), isFalse);
  });

  test('unknown and ch.39 types are preserved verbatim', () {
    final record = decodeRecords(encodeRecord(
      type: RecordType.vascularSummary,
      version: 1,
      seq: 9,
      utcSeconds: 30,
      payload: [1, 2, 3, 4],
    )).single;
    expect(record, isA<UnknownRecord>());
    expect(record.payload, [1, 2, 3, 4]);
  });

  test('concatenated records decode in order', () {
    final bytes = Uint8List.fromList([
      ...encodeRecord(
          type: RecordType.minuteStats,
          version: 1,
          seq: 1,
          utcSeconds: 0,
          payload: minutePayloadV1()),
      ...encodeRecord(
          type: RecordType.spotSpo2,
          version: 1,
          seq: 2,
          utcSeconds: 60,
          payload: [97, 70, 12, 90]),
    ]);
    final records = decodeRecords(bytes);
    expect(records.map((r) => r.seq), [1, 2]);
    expect((records[1] as SpotSpo2Record).spo2, 97);
  });

  test('bad CRC throws with the seq, never silently skips', () {
    final bytes = encodeRecord(
      type: RecordType.minuteStats,
      version: 1,
      seq: 4242,
      utcSeconds: 0,
      payload: minutePayloadV1(),
    );
    bytes[14] ^= 0xff;
    expect(
      () => decodeRecords(bytes),
      throwsA(isA<RecordFormatException>()
          .having((e) => e.seq, 'seq', 4242)),
    );
  });

  test('partial record waits for more bytes; truncated stream throws', () {
    final bytes = encodeRecord(
      type: RecordType.minuteStats,
      version: 1,
      seq: 3,
      utcSeconds: 0,
      payload: minutePayloadV1(),
    );
    expect(tryDecodeRecord(bytes.sublist(0, 10)), isNull);
    expect(tryDecodeRecord(bytes.sublist(0, bytes.length - 1)), isNull);
    expect(() => decodeRecords(bytes.sublist(0, bytes.length - 1)),
        throwsA(isA<RecordFormatException>()));
  });
}
