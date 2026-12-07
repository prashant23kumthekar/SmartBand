import 'dart:async';
import 'dart:typed_data';

import 'package:smartband_companion/models.dart';
import 'package:smartband_companion/ota/protocol.dart';
import 'package:smartband_companion/parsing.dart';
import 'package:universal_ble/universal_ble.dart';

class DfuProgress {
  DfuProgress({
    required this.phase,
    required this.bytes,
    required this.total,
  });

  final String phase;
  final int bytes;
  final int total;

  double get fraction => total == 0 ? 0 : bytes / total;
}

/// BLE DFU against the custom GATT service in `btl/src/ble_dfu.c`.
class DfuSession {
  Future<void> transfer({
    required String deviceId,
    required Uint8List image,
    required String version,
    void Function(DfuProgress progress)? onProgress,
    bool Function()? isCancelled,
  }) async {
    void report(String phase, [int bytes = 0]) {
      onProgress?.call(
        DfuProgress(phase: phase, bytes: bytes, total: image.length),
      );
    }

    report('connecting');
    await UniversalBle.connect(deviceId, timeout: const Duration(seconds: 20));
    final services = await UniversalBle.discoverServices(deviceId);
    try {
      await UniversalBle.requestMtu(deviceId, 247);
    } catch (_) {}

    String? control;
    String? data;
    String? serviceUuid;
    for (final service in services) {
      if (canonicalUuid(service.uuid) != canonicalUuid(BandIds.otaService)) {
        continue;
      }
      serviceUuid = service.uuid;
      for (final ch in service.characteristics) {
        final id = canonicalUuid(ch.uuid);
        if (id == canonicalUuid(BandIds.otaControl)) control = ch.uuid;
        if (id == canonicalUuid(BandIds.otaData)) data = ch.uuid;
      }
    }
    if (serviceUuid == null || control == null || data == null) {
      throw StateError(
        'This device is not in DFU mode. Hold the DFU button through reset '
        'until it advertises as ${BandIds.dfuName}.',
      );
    }

    final digest = sha256Bytes(image);
    final start = startCommand(
      size: image.length,
      version: packFirmwareVersion(version),
      sha256: digest,
    );
    report('transferring');
    await UniversalBle.write(deviceId, serviceUuid, control, start);

    const payload = 192;
    var offset = 0;
    while (offset < image.length) {
      if (isCancelled?.call() == true) {
        await UniversalBle.write(
          deviceId,
          serviceUuid,
          control,
          Uint8List.fromList([otaOpAbort]),
        );
        throw StateError('Update cancelled.');
      }
      final end = (offset + payload) > image.length ? image.length : offset + payload;
      final chunk = dataChunk(
        offset: offset,
        payload: image.sublist(offset, end),
      );
      await UniversalBle.write(
        deviceId,
        serviceUuid,
        data,
        chunk,
        withoutResponse: true,
      );
      offset = end;
      if (offset % 4096 == 0 || offset == image.length) {
        report('transferring', offset);
      }
      await Future<void>.delayed(const Duration(milliseconds: 8));
    }

    report('verifying', image.length);
    await UniversalBle.write(
      deviceId,
      serviceUuid,
      control,
      Uint8List.fromList([otaOpValidate]),
    );
    await Future<void>.delayed(const Duration(milliseconds: 400));
    report('rebooting', image.length);
    await UniversalBle.write(
      deviceId,
      serviceUuid,
      control,
      Uint8List.fromList([otaOpActivate]),
    );
  }
}
