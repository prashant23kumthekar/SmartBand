import 'dart:async';
import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:smartband_companion/data/band_records.dart';
import 'package:smartband_companion/data/band_repository.dart';
import 'package:smartband_companion/sync/sync_engine.dart';

Uint8List minuteBytes(int seq) => encodeRecord(
      type: RecordType.minuteStats,
      version: 1,
      seq: seq,
      utcSeconds: 1767225600 + seq * 60,
      payload: [70, 65, 80, 95, 10, 0, 1, 50, 0, 100, 40, 0, 98, 140, 0, 80],
    );

Uint8List gapBytes(int seq, int firstLost, int lastLost) => encodeRecord(
      type: RecordType.event,
      version: 1,
      seq: seq,
      utcSeconds: 1767225600 + seq * 60,
      payload: [
        BandEventCode.dataLoss.wire,
        firstLost & 0xff, (firstLost >> 8) & 0xff, 0, 0,
        lastLost & 0xff, (lastLost >> 8) & 0xff, 0, 0,
      ],
    );

/// Fake band: serves [records] from the requested seq, in fixed-size chunks
/// that split records arbitrarily. Each syncBegin re-serves from that seq
/// and then closes the chunk stream, like a link that drops after a burst.
class FakeBand implements SyncTransport {
  FakeBand(this.records, {this.chunkBytes = 7, this.dropSeqsOnce = const {}});

  final Map<int, Uint8List> records;
  final int chunkBytes;

  /// Seqs withheld on the first serve only, to force a retransmit.
  final Set<int> dropSeqsOnce;
  final _dropped = <int>{};

  final begins = <int>[];
  final acks = <int>[];
  final erases = <int>[];
  List<int> _pendingBytes = const [];

  @override
  Future<BandSyncInfo> getInfo() async => BandSyncInfo(
        oldestSeq: records.keys.reduce((a, b) => a < b ? a : b),
        newestSeq: records.keys.reduce((a, b) => a > b ? a : b),
      );

  @override
  Stream<Uint8List> get dataChunks {
    late StreamController<Uint8List> controller;
    controller = StreamController<Uint8List>(onListen: () {
      final bytes = _pendingBytes;
      for (var i = 0; i < bytes.length; i += chunkBytes) {
        final end =
            i + chunkBytes > bytes.length ? bytes.length : i + chunkBytes;
        controller.add(Uint8List.fromList(bytes.sublist(i, end)));
      }
      controller.close();
    });
    return controller.stream;
  }

  @override
  Future<void> syncBegin(int fromSeq) async {
    begins.add(fromSeq);
    final seqs = records.keys.where((s) => s >= fromSeq).toList()..sort();
    final bytes = <int>[];
    for (final seq in seqs) {
      if (dropSeqsOnce.contains(seq) && !_dropped.contains(seq)) {
        _dropped.add(seq);
        continue;
      }
      bytes.addAll(records[seq]!);
    }
    _pendingBytes = bytes;
  }

  @override
  Future<void> syncAck(int lastGoodSeq) async => acks.add(lastGoodSeq);

  @override
  Future<void> eraseUpto(int seq) async => erases.add(seq);
}

void main() {
  test('chunked sync commits, acks and only then erases', () async {
    final repo = InMemoryBandRepository();
    final band = FakeBand({for (var s = 1; s <= 20; s++) s: minuteBytes(s)});
    final engine = SyncEngine(repository: repo, deviceId: 'band-1');
    final result = await engine.run(band);

    expect(result.complete, isTrue);
    expect(result.inserted, 20);
    expect(result.committedSeq, 20);
    expect(await repo.committedSeq('band-1'), 20);
    expect(band.begins, [1]);
    expect(band.acks, contains(16)); // window ack
    expect(band.erases, [20]);
    expect(engine.state, SyncState.done);
  });

  test('resume starts after the committed cursor, dedupes re-sends',
      () async {
    final repo = InMemoryBandRepository();
    await repo.upsertRecords(
        'band-1', decodeRecords(minuteBytes(1)));
    await repo.setCommittedSeq('band-1', 5);
    final band = FakeBand({for (var s = 1; s <= 8; s++) s: minuteBytes(s)});
    final result =
        await SyncEngine(repository: repo, deviceId: 'band-1').run(band);

    expect(band.begins.first, 6);
    expect(result.complete, isTrue);
    expect(result.inserted, 3);
    expect(band.erases, [8]);
  });

  test('missing seq triggers retransmit request and then completes',
      () async {
    final repo = InMemoryBandRepository();
    final band = FakeBand(
      {for (var s = 1; s <= 10; s++) s: minuteBytes(s)},
      dropSeqsOnce: {4},
    );
    final result =
        await SyncEngine(repository: repo, deviceId: 'band-1').run(band);

    expect(result.complete, isTrue);
    expect(result.retransmitRequests, greaterThanOrEqualTo(1));
    expect(band.acks, contains(3)); // SYNC_ACK(last_good) at the gap
    expect(await repo.hasRecord('band-1', 4), isTrue);
    expect(band.erases, [10]);
  });

  test('band-reported data loss becomes an explicit gap, sync completes',
      () async {
    final repo = InMemoryBandRepository();
    final band = FakeBand({
      1: minuteBytes(1),
      2: minuteBytes(2),
      6: gapBytes(6, 3, 5),
      7: minuteBytes(7),
    });
    final result =
        await SyncEngine(repository: repo, deviceId: 'band-1').run(band);

    expect(result.complete, isTrue);
    expect(result.gapsRecorded, 1);
    final gaps = await repo.gaps('band-1');
    expect(gaps.single.firstLostSeq, 3);
    expect(gaps.single.lastLostSeq, 5);
    expect(band.erases, [7]);
  });

  test('cursor behind band oldest records a synthesised gap', () async {
    final repo = InMemoryBandRepository();
    await repo.setCommittedSeq('band-1', 2);
    final band = FakeBand({for (var s = 10; s <= 12; s++) s: minuteBytes(s)});
    final result =
        await SyncEngine(repository: repo, deviceId: 'band-1').run(band);

    expect(result.complete, isTrue);
    expect(result.gapsRecorded, 1);
    final gaps = await repo.gaps('band-1');
    expect(gaps.single.firstLostSeq, 3);
    expect(gaps.single.lastLostSeq, 9);
  });

  test('unrecoverable gap fails resumably and never erases', () async {
    final repo = InMemoryBandRepository();
    // Seq 3 never arrives, no gap record: retransmits exhaust.
    final band = FakeBand({1: minuteBytes(1), 2: minuteBytes(2), 4: minuteBytes(4)});
    final engine =
        SyncEngine(repository: repo, deviceId: 'band-1', maxRetransmits: 2);
    final result = await engine.run(band);

    expect(result.complete, isFalse);
    expect(result.committedSeq, 2);
    expect(await repo.committedSeq('band-1'), 2);
    expect(band.erases, isEmpty);
    expect(engine.state, SyncState.failed);
  });

  test('corrupt chunk is not committed and does not erase', () async {
    final repo = InMemoryBandRepository();
    final corrupt = minuteBytes(2);
    corrupt[14] ^= 0xff;
    final band = FakeBand({1: minuteBytes(1), 2: corrupt, 3: minuteBytes(3)});
    final result = await SyncEngine(
            repository: repo, deviceId: 'band-1', maxRetransmits: 1)
        .run(band);

    expect(result.complete, isFalse);
    expect(await repo.hasRecord('band-1', 2), isFalse);
    expect(band.erases, isEmpty);
  });
}
