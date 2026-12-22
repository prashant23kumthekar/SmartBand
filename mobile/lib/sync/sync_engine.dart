import 'dart:async';
import 'dart:typed_data';

import 'package:smartband_companion/data/band_records.dart';
import 'package:smartband_companion/data/band_repository.dart';

/// Chunked, resumable record sync (plan ch. 7 sync protocol, ch. 13
/// `sync_engine`, ch. 27.4, ch. 28 `SyncEngine`).
///
///   SET_TIME / GET_INFO -> SYNC_BEGIN(from_seq) -> DATA chunks
///   -> SYNC_ACK(last_good_seq) [window advance / retransmit on gap]
///   -> commit to local DB -> ERASE_UPTO(committed_seq)
///
/// Invariants:
///  * at-least-once delivery, de-duplicated by (device_id, seq);
///  * the cursor in the repository is the resume point, so a dropped link
///    or killed app resumes instead of restarting;
///  * ERASE_UPTO only ever names a seq already committed locally — the band
///    never deletes data the phone has not stored;
///  * a seq jump is either filled by retransmit or recorded as an explicit
///    [GapRecord]; history is never silently joined across missing data;
///  * a bad CRC discards the partial buffer and asks for retransmit from
///    the last good seq; bytes are never skipped to "resync" by guessing.

class BandSyncInfo {
  const BandSyncInfo({
    required this.oldestSeq,
    required this.newestSeq,
    this.firmwareVersion = '',
  });

  final int oldestSeq;
  final int newestSeq;
  final String firmwareVersion;
}

/// BLE side of the protocol. Implemented over the band GATT service by the
/// device layer; faked in tests. [dataChunks] must tolerate being listened
/// to again after a retransmit request (broadcast stream): chunks may split
/// records at arbitrary byte boundaries and may arrive out of order within
/// the in-flight window (plan ch. 7: up to 16 chunks). The stream must
/// close or error when the link drops, so the engine can resume.
abstract interface class SyncTransport {
  Future<BandSyncInfo> getInfo();
  Future<void> syncBegin(int fromSeq);
  Stream<Uint8List> get dataChunks;
  Future<void> syncAck(int lastGoodSeq);
  Future<void> eraseUpto(int seq);
}

enum SyncState {
  idle,
  requestingInfo,
  syncing,
  committing,
  erasing,
  done,
  failed,
}

class SyncResult {
  const SyncResult({
    required this.complete,
    required this.inserted,
    required this.duplicates,
    required this.gapsRecorded,
    required this.retransmitRequests,
    required this.committedSeq,
    this.error,
  });

  /// True when every seq up to the band's newest is committed locally
  /// (explicit gaps count as committed).
  final bool complete;
  final int inserted;
  final int duplicates;
  final int gapsRecorded;
  final int retransmitRequests;

  /// Cursor after this run; the next run resumes at committedSeq + 1.
  final int? committedSeq;
  final Object? error;
}

class SyncEngine {
  SyncEngine({
    required this.repository,
    required this.deviceId,
    this.ackEveryRecords = 16,
    this.maxRetransmits = 3,
    this.onState,
  });

  final BandRepository repository;
  final String deviceId;

  /// Window size: commit + SYNC_ACK after this many contiguous records.
  final int ackEveryRecords;

  /// Retransmit attempts (gap, CRC failure, or stream ending early) before
  /// the run fails resumably with the cursor persisted.
  final int maxRetransmits;
  final void Function(SyncState state)? onState;

  SyncState _state = SyncState.idle;
  SyncState get state => _state;

  void _setState(SyncState next) {
    _state = next;
    onState?.call(next);
  }

  Future<SyncResult> run(SyncTransport transport) async {
    var inserted = 0;
    var duplicates = 0;
    var gapsRecorded = 0;
    var retransmits = 0;

    _setState(SyncState.requestingInfo);
    final BandSyncInfo info;
    try {
      info = await transport.getInfo();
    } catch (error) {
      _setState(SyncState.failed);
      return SyncResult(
        complete: false,
        inserted: 0,
        duplicates: 0,
        gapsRecorded: 0,
        retransmitRequests: 0,
        committedSeq: await repository.committedSeq(deviceId),
        error: error,
      );
    }

    final cursor = await repository.committedSeq(deviceId);
    // Fresh device: start at the band's oldest record, no gap. Known
    // device whose cursor fell behind the band's oldest: the seqs in
    // between were dropped on the band and become an explicit gap.
    var lastContiguous = cursor ?? info.oldestSeq - 1;
    if (cursor != null && info.oldestSeq > cursor + 1) {
      final gap = GapRecord.synthesised(
        firstLostSeq: cursor + 1,
        lastLostSeq: info.oldestSeq - 1,
        utcSeconds: DateTime.now().millisecondsSinceEpoch ~/ 1000,
      );
      inserted += await repository.upsertRecords(deviceId, [gap]);
      gapsRecorded++;
      lastContiguous = info.oldestSeq - 1;
      await repository.setCommittedSeq(deviceId, lastContiguous);
    }

    if (lastContiguous >= info.newestSeq) {
      _setState(SyncState.done);
      return SyncResult(
        complete: true,
        inserted: inserted,
        duplicates: duplicates,
        gapsRecorded: gapsRecorded,
        retransmitRequests: retransmits,
        committedSeq: lastContiguous,
      );
    }

    _setState(SyncState.syncing);
    final pending = <int, BandRecord>{};
    var toCommit = <BandRecord>[];
    int? retransmitRequestedFor;

    Future<void> commit({required bool ack}) async {
      if (toCommit.isEmpty) return;
      _setState(SyncState.committing);
      inserted += await repository.upsertRecords(deviceId, toCommit);
      toCommit = <BandRecord>[];
      await repository.setCommittedSeq(deviceId, lastContiguous);
      if (ack) await transport.syncAck(lastContiguous);
      _setState(SyncState.syncing);
    }

    // Accept one record into the contiguous chain, draining any buffered
    // out-of-order records that now connect. Returns false if buffered.
    bool accept(BandRecord record) {
      if (record is GapRecord &&
          record.firstLostSeq <= lastContiguous + 1 &&
          record.lastLostSeq >= lastContiguous + 1) {
        // Band-reported data loss covering the missing range.
        toCommit.add(record);
        gapsRecorded++;
        lastContiguous = record.seq;
        return true;
      }
      if (record.seq == lastContiguous + 1) {
        toCommit.add(record);
        lastContiguous = record.seq;
        return true;
      }
      return false;
    }

    Future<void> handle(BandRecord record) async {
      if (record.seq <= lastContiguous || pending.containsKey(record.seq)) {
        duplicates++;
        return;
      }
      if (!accept(record)) {
        pending[record.seq] = record;
        // Gap in the window: SYNC_ACK(last_good) asks the band to
        // retransmit from last_good + 1 (plan ch. 7). Once per missing seq.
        if (retransmitRequestedFor != lastContiguous + 1) {
          retransmitRequestedFor = lastContiguous + 1;
          retransmits++;
          await transport.syncAck(lastContiguous);
        }
        return;
      }
      retransmitRequestedFor = null;
      while (true) {
        var next = pending.remove(lastContiguous + 1);
        if (next == null) {
          // A buffered gap record may cover the missing range even though
          // its own seq is further ahead.
          for (final candidate in pending.values) {
            if (candidate is GapRecord &&
                candidate.covers(lastContiguous + 1)) {
              next = candidate;
              break;
            }
          }
          if (next != null) pending.remove(next.seq);
        }
        if (next == null || !accept(next)) break;
      }
      if (toCommit.length >= ackEveryRecords) await commit(ack: true);
    }

    Object? failure;
    for (var attempt = 0; attempt <= maxRetransmits; attempt++) {
      if (lastContiguous >= info.newestSeq) break;
      final buffer = <int>[];
      try {
        await transport.syncBegin(lastContiguous + 1);
        await for (final chunk in transport.dataChunks) {
          buffer.addAll(chunk);
          while (true) {
            final decoded = tryDecodeRecord(Uint8List.fromList(buffer));
            if (decoded == null) break;
            buffer.removeRange(0, decoded.bytesConsumed);
            await handle(decoded.record);
            if (lastContiguous >= info.newestSeq) break;
          }
          if (lastContiguous >= info.newestSeq) break;
        }
      } on RecordFormatException catch (error) {
        // Bad CRC / implausible length: drop the partial buffer (never
        // guess a resync point) and retransmit from the last good seq.
        failure = error;
        retransmits++;
        await transport.syncAck(lastContiguous);
        continue;
      } catch (error) {
        failure = error;
        break;
      }
      if (lastContiguous < info.newestSeq) {
        // Stream ended early (link drop): resume from the cursor.
        retransmits++;
        retransmitRequestedFor = null;
      }
    }

    await commit(ack: lastContiguous < info.newestSeq);
    final complete = lastContiguous >= info.newestSeq;
    if (complete) {
      // Only now may the band free flash, and only up to what is committed.
      _setState(SyncState.erasing);
      await transport.eraseUpto(lastContiguous);
      _setState(SyncState.done);
    } else {
      _setState(SyncState.failed);
    }
    return SyncResult(
      complete: complete,
      inserted: inserted,
      duplicates: duplicates,
      gapsRecorded: gapsRecorded,
      retransmitRequests: retransmits,
      committedSeq: lastContiguous,
      error: complete ? null : failure,
    );
  }
}
