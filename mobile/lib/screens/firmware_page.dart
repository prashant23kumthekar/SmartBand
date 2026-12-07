import 'dart:io';
import 'dart:typed_data';

import 'package:flutter/material.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:smartband_companion/band_controller.dart';
import 'package:smartband_companion/models.dart';
import 'package:smartband_companion/ota/dfu.dart';
import 'package:smartband_companion/ota/protocol.dart';
import 'package:smartband_companion/ota/server.dart';
import 'package:smartband_companion/theme.dart';
import 'package:smartband_companion/widgets.dart';

class FirmwarePage extends StatefulWidget {
  const FirmwarePage({super.key, required this.band, this.embedded = false});
  final BandController band;
  final bool embedded;

  @override
  State<FirmwarePage> createState() => _FirmwarePageState();
}

class _FirmwarePageState extends State<FirmwarePage> {
  final _server = TextEditingController(text: 'http://127.0.0.1:8080');
  final _deviceId = TextEditingController();
  final _token = TextEditingController();
  final _localPath = TextEditingController();
  UpdateOffer? _offer;
  Uint8List? _image;
  String _phase = 'idle';
  int _bytes = 0;
  int _total = 0;
  String? _error;
  bool _busy = false;
  bool _cancel = false;

  String get _current => widget.band.metrics.firmware ?? '0.4.0';

  @override
  void initState() {
    super.initState();
    _restore();
  }

  Future<void> _restore() async {
    final prefs = await SharedPreferences.getInstance();
    _server.text = prefs.getString('ota.server') ?? _server.text;
    _deviceId.text = prefs.getString('ota.device') ?? widget.band.deviceName;
    _token.text = prefs.getString('ota.token') ?? '';
    if (mounted) setState(() {});
  }

  Future<void> _persist() async {
    final prefs = await SharedPreferences.getInstance();
    await prefs.setString('ota.server', _server.text.trim());
    await prefs.setString('ota.device', _deviceId.text.trim());
    await prefs.setString('ota.token', _token.text.trim());
  }

  @override
  void dispose() {
    _server.dispose();
    _deviceId.dispose();
    _token.dispose();
    _localPath.dispose();
    super.dispose();
  }

  Future<void> _checkServer() async {
    setState(() {
      _busy = true;
      _error = null;
      _offer = null;
    });
    await _persist();
    try {
      final client = OtaServer(
        baseUrl: _server.text.trim(),
        deviceId: _deviceId.text.trim(),
        token: _token.text.trim(),
      );
      final offer = await client.latest(currentVersion: _current);
      setState(() {
        _offer = offer;
        if (offer == null) {
          _error = 'No firmware update is available for this version.';
        }
      });
    } catch (error) {
      setState(() => _error = '$error');
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  Future<void> _loadLocal() async {
    final path = _localPath.text.trim();
    if (path.isEmpty) return;
    try {
      final bytes = await File(path).readAsBytes();
      setState(() {
        _image = bytes;
        _offer = UpdateOffer(
          releaseId: 'local',
          version: _bump(_current),
          sizeBytes: bytes.length,
          sha256: sha256Hex(bytes),
          notes: 'Local image $path',
          packageUrl: path,
        );
        _error = null;
      });
    } catch (error) {
      setState(() => _error = 'Could not read $path\n$error');
    }
  }

  String _bump(String version) {
    final packed = packFirmwareVersion(version) + 1;
    return '${(packed >> 16) & 0xff}.${(packed >> 8) & 0xff}.${packed & 0xff}';
  }

  Future<void> _start() async {
    final battery = widget.band.metrics.battery;
    if (battery != null && battery < 20) {
      final go = await showDialog<bool>(
        context: context,
        builder: (context) => AlertDialog(
          backgroundColor: Whoop.card,
          title: const Text('Low battery'),
          content: Text(
            'The band is at $battery%. An interrupted update can leave it in recovery mode.',
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.pop(context, false),
              child: const Text('Cancel'),
            ),
            TextButton(
              onPressed: () => Navigator.pop(context, true),
              child: const Text('Update anyway'),
            ),
          ],
        ),
      );
      if (go != true) return;
    }

    setState(() {
      _busy = true;
      _cancel = false;
      _error = null;
      _phase = 'downloading';
    });
    try {
      var image = _image;
      final offer = _offer;
      if (image == null && offer != null && offer.releaseId != 'local') {
        final client = OtaServer(
          baseUrl: _server.text.trim(),
          deviceId: _deviceId.text.trim(),
          token: _token.text.trim(),
        );
        image = await client.download(offer);
        _image = image;
      }
      if (image == null) {
        throw StateError('Download or choose a firmware image first.');
      }
      final previousId = widget.band.connectedId;
      setState(() => _phase = 'entering bootloader');
      if (widget.band.link == LinkState.connected) {
        await widget.band.requestDfu();
        await widget.band.waitUntilDisconnected();
        await Future<void>.delayed(const Duration(seconds: 2));
      }
      setState(() => _phase = 'scanning');
      await widget.band.startScan();
      DiscoveredBand? dfu;
      for (var i = 0; i < 30; i++) {
        for (final item in widget.band.discovered) {
          if (item.name.toLowerCase().contains('dfu')) {
            dfu = item;
            break;
          }
        }
        if (dfu != null) break;
        await Future<void>.delayed(const Duration(milliseconds: 400));
      }
      await widget.band.stopScan();
      final targetId = dfu?.id ?? previousId;
      if (targetId == null) {
        throw StateError(
          'The band did not stay in the bootloader. Connect it, then tap Install.',
        );
      }
      setState(() => _phase = 'transferring');
      await DfuSession().transfer(
        deviceId: targetId,
        image: image,
        version: offer?.version ?? _bump(_current),
        isCancelled: () => _cancel,
        onProgress: (progress) {
          if (!mounted) return;
          setState(() {
            _phase = progress.phase;
            _bytes = progress.bytes;
            _total = progress.total;
          });
        },
      );
      if (offer != null && offer.releaseId != 'local') {
        await OtaServer(
          baseUrl: _server.text.trim(),
          deviceId: _deviceId.text.trim(),
          token: _token.text.trim(),
        ).report(
          releaseId: offer.releaseId,
          result: 'success',
          startingVersion: _current,
          targetVersion: offer.version,
          bytesSent: image.length,
        );
      }
      setState(() => _phase = 'done');
    } catch (error) {
      setState(() {
        _error = '$error';
        _phase = 'error';
      });
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    return AnimatedBuilder(
      animation: widget.band,
      builder: (context, _) {
        return Scaffold(
          backgroundColor: Whoop.background,
          appBar: widget.embedded
              ? null
              : AppBar(title: const Text('Firmware update')),
          body: SafeArea(
            child: ListView(
            padding: const EdgeInsets.fromLTRB(20, 16, 20, 88),
            children: [
              if (widget.embedded) ...[
                const Text(
                  'UPDATE',
                  style: TextStyle(
                    color: Whoop.secondary,
                    fontSize: 11,
                    fontWeight: FontWeight.w600,
                    letterSpacing: 1.6,
                  ),
                ),
                const SizedBox(height: 8),
                const Text(
                  'Firmware update',
                  style: TextStyle(fontSize: 28, fontWeight: FontWeight.w600),
                ),
                const SizedBox(height: 16),
              ],
              WhoopCard(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      'Current ${_current}',
                      style: const TextStyle(
                        fontSize: 20,
                        fontWeight: FontWeight.w600,
                      ),
                    ),
                    Text(
                      '${widget.band.deviceName} · ${widget.band.metrics.battery ?? '—'}%',
                      style: const TextStyle(color: Whoop.secondary),
                    ),
                  ],
                ),
              ),
              const SizedBox(height: 12),
              const WhoopCard(
                child: Text(
                  'Install commands the band to reboot into the bootloader and stay '
                  'there (SmartBand-DFU). The phone then writes the image in chunks. '
                  'The hardware DFU button is only a fallback if the application is gone.',
                ),
              ),
              const SizedBox(height: 16),
              TextField(
                controller: _server,
                decoration: const InputDecoration(
                  labelText: 'Update server',
                  hintText: 'http://127.0.0.1:8080',
                ),
              ),
              TextField(
                controller: _deviceId,
                decoration: const InputDecoration(labelText: 'Device ID'),
              ),
              TextField(
                controller: _token,
                decoration: const InputDecoration(labelText: 'Device token'),
                obscureText: true,
              ),
              const SizedBox(height: 12),
              FilledButton(
                onPressed: _busy ? null : _checkServer,
                child: const Text('Check for update'),
              ),
              const SizedBox(height: 16),
              TextField(
                controller: _localPath,
                decoration: const InputDecoration(
                  labelText: 'Or local zephyr.bin path',
                ),
              ),
              TextButton(
                onPressed: _busy ? null : _loadLocal,
                child: const Text('Use local image'),
              ),
              if (_offer != null) ...[
                const SizedBox(height: 8),
                WhoopCard(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        '${_offer!.version}  ·  ${(_offer!.sizeBytes / 1024).toStringAsFixed(0)} KB',
                        style: const TextStyle(fontWeight: FontWeight.w600),
                      ),
                      if (_offer!.notes.isNotEmpty) Text(_offer!.notes),
                    ],
                  ),
                ),
                const SizedBox(height: 8),
                FilledButton(
                  onPressed: _busy ? null : _start,
                  child: const Text('Install over Bluetooth'),
                ),
                if (_busy)
                  TextButton(
                    onPressed: () => _cancel = true,
                    child: const Text('Cancel'),
                  ),
              ],
              if (_phase != 'idle') ...[
                const SizedBox(height: 16),
                Text(_phase.toUpperCase()),
                LinearProgressIndicator(
                  value: _total == 0 ? null : _bytes / _total,
                ),
                Text(
                  '$_bytes / $_total',
                  style: const TextStyle(color: Whoop.secondary),
                ),
              ],
              if (_error != null) ...[
                const SizedBox(height: 12),
                Text(_error!, style: const TextStyle(color: Whoop.peak)),
                TextButton(
                  onPressed: _busy ? null : _start,
                  child: const Text('Retry'),
                ),
              ],
            ],
          ),
          ),
        );
      },
    );
  }
}
