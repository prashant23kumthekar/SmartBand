import 'package:smartband_companion/data/band_records.dart';

/// Local record store (plan ch. 13 `local_db`, ch. 28 `BandDatabase`).
///
/// The plan's tables (hr_minute, activity_minute, sleep_epoch, event,
/// sync_state, ...) are keyed and indexed by (device_id, seq) and UTC time.
/// This interface is that contract; [InMemoryBandRepository] is the pure-Dart
/// implementation used until a SQLite (Room/GRDB-equivalent) store is wired
/// in behind the same interface, so no new pubspec dependency is taken here.
/// The existing SharedPreferences health snapshot is untouched.
abstract interface class BandRepository {
  /// Transactional upsert of a decoded batch, de-duplicated by
  /// (device_id, seq) (plan ch. 7). Returns how many records were new.
  /// Either the whole batch lands or none of it does.
  Future<int> upsertRecords(String deviceId, List<BandRecord> records);

  Future<bool> hasRecord(String deviceId, int seq);

  /// Highest seq stored for the device, or null if none.
  Future<int?> lastSeq(String deviceId);

  /// Sync cursor: highest seq committed contiguously (gaps explicitly
  /// recorded count as committed). This is the resume point and the only
  /// seq ERASE_UPTO may name (plan ch. 7, 13).
  Future<int?> committedSeq(String deviceId);

  Future<void> setCommittedSeq(String deviceId, int seq);

  Future<List<BandRecord>> recordsInRange(
    String deviceId, {
    required int fromSeq,
    required int toSeq,
  });

  Future<List<MinuteRecord>> minutesBetween(
    String deviceId, {
    required DateTime fromUtc,
    required DateTime toUtc,
  });

  Future<List<GapRecord>> gaps(String deviceId);

  /// Records not yet acknowledged by cloud upload, oldest first
  /// (plan ch. 13 `cloud_sync`: idempotent by (device_id, seq)).
  Future<List<BandRecord>> pendingUpload(String deviceId, {int limit = 500});

  Future<void> markUploaded(String deviceId, int uptoSeq);
}

class _DeviceStore {
  final records = <int, BandRecord>{};
  int? committedSeq;
  int uploadedUptoSeq = -1;
}

class InMemoryBandRepository implements BandRepository {
  final _devices = <String, _DeviceStore>{};

  _DeviceStore _store(String deviceId) =>
      _devices.putIfAbsent(deviceId, _DeviceStore.new);

  @override
  Future<int> upsertRecords(String deviceId, List<BandRecord> records) async {
    // Validate the whole batch before mutating: transactional commit.
    final seen = <int>{};
    for (final record in records) {
      if (record.seq < 0) {
        throw ArgumentError('negative seq ${record.seq}');
      }
      seen.add(record.seq);
    }
    final store = _store(deviceId);
    var inserted = 0;
    for (final record in records) {
      if (!store.records.containsKey(record.seq)) inserted++;
      // At-least-once delivery: a re-sent record overwrites with identical
      // content; first copy wins for synthesised gaps (empty payload).
      store.records.putIfAbsent(record.seq, () => record);
    }
    return inserted;
  }

  @override
  Future<bool> hasRecord(String deviceId, int seq) async =>
      _store(deviceId).records.containsKey(seq);

  @override
  Future<int?> lastSeq(String deviceId) async {
    final seqs = _store(deviceId).records.keys;
    if (seqs.isEmpty) return null;
    return seqs.reduce((a, b) => a > b ? a : b);
  }

  @override
  Future<int?> committedSeq(String deviceId) async =>
      _store(deviceId).committedSeq;

  @override
  Future<void> setCommittedSeq(String deviceId, int seq) async {
    final store = _store(deviceId);
    final current = store.committedSeq;
    // Cursor never moves backwards, even if a stale sync finishes late.
    if (current == null || seq > current) store.committedSeq = seq;
  }

  @override
  Future<List<BandRecord>> recordsInRange(
    String deviceId, {
    required int fromSeq,
    required int toSeq,
  }) async {
    final rows = _store(deviceId)
        .records
        .values
        .where((r) => r.seq >= fromSeq && r.seq <= toSeq)
        .toList()
      ..sort((a, b) => a.seq.compareTo(b.seq));
    return rows;
  }

  @override
  Future<List<MinuteRecord>> minutesBetween(
    String deviceId, {
    required DateTime fromUtc,
    required DateTime toUtc,
  }) async {
    final rows = _store(deviceId)
        .records
        .values
        .whereType<MinuteRecord>()
        .where((r) =>
            !r.timeUtc.isBefore(fromUtc) && r.timeUtc.isBefore(toUtc))
        .toList()
      ..sort((a, b) => a.seq.compareTo(b.seq));
    return rows;
  }

  @override
  Future<List<GapRecord>> gaps(String deviceId) async {
    final rows = _store(deviceId).records.values.whereType<GapRecord>().toList()
      ..sort((a, b) => a.firstLostSeq.compareTo(b.firstLostSeq));
    return rows;
  }

  @override
  Future<List<BandRecord>> pendingUpload(
    String deviceId, {
    int limit = 500,
  }) async {
    final store = _store(deviceId);
    final rows = store.records.values
        .where((r) => r.seq > store.uploadedUptoSeq && r.payload.isNotEmpty)
        .toList()
      ..sort((a, b) => a.seq.compareTo(b.seq));
    return rows.take(limit).toList();
  }

  @override
  Future<void> markUploaded(String deviceId, int uptoSeq) async {
    final store = _store(deviceId);
    if (uptoSeq > store.uploadedUptoSeq) store.uploadedUptoSeq = uptoSeq;
  }
}
