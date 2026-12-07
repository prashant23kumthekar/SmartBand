import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import 'package:smartband_companion/ota/protocol.dart';

class UpdateOffer {
  UpdateOffer({
    required this.releaseId,
    required this.version,
    required this.sizeBytes,
    required this.sha256,
    required this.notes,
    required this.packageUrl,
  });

  final String releaseId;
  final String version;
  final int sizeBytes;
  final String sha256;
  final String notes;
  final String packageUrl;

  factory UpdateOffer.fromJson(Map<String, dynamic> json) {
    return UpdateOffer(
      releaseId: json['release_id'] as String,
      version: json['version'] as String,
      sizeBytes: json['size_bytes'] as int,
      sha256: json['sha256'] as String,
      notes: json['release_notes'] as String? ?? '',
      packageUrl: json['package_url'] as String,
    );
  }
}

class OtaServer {
  OtaServer({required this.baseUrl, this.deviceId = '', this.token = ''});

  final String baseUrl;
  final String deviceId;
  final String token;

  Uri get _root => Uri.parse(baseUrl.endsWith('/') ? baseUrl : '$baseUrl/');

  Future<UpdateOffer?> latest({
    required String currentVersion,
    String hwId = 'NRF52840-PM-A',
  }) async {
    if (baseUrl.isEmpty || deviceId.isEmpty || token.isEmpty) {
      return null;
    }
    final uri = _root.resolve('api/v1/devices/$deviceId/updates/latest').replace(
      queryParameters: {
        'hw_id': hwId,
        'current_version': currentVersion,
        'channel': 'stable',
      },
    );
    final client = HttpClient();
    try {
      final request = await client.getUrl(uri);
      request.headers.set(HttpHeaders.authorizationHeader, 'Bearer $token');
      final response = await request.close();
      final body = await utf8.decoder.bind(response).join();
      if (response.statusCode != 200) {
        throw HttpException('Update check failed (${response.statusCode})');
      }
      final json = jsonDecode(body) as Map<String, dynamic>;
      if (json['update_available'] != true) return null;
      return UpdateOffer.fromJson(json);
    } finally {
      client.close();
    }
  }

  Future<Uint8List> download(UpdateOffer offer) async {
    final uri = offer.packageUrl.startsWith('http')
        ? Uri.parse(offer.packageUrl)
        : _root.resolve(offer.packageUrl.replaceFirst(RegExp(r'^/'), ''));
    final client = HttpClient();
    try {
      final request = await client.getUrl(uri);
      final response = await request.close();
      if (response.statusCode != 200 && response.statusCode != 206) {
        throw HttpException('Download failed (${response.statusCode})');
      }
      final builder = BytesBuilder(copy: false);
      await for (final chunk in response) {
        builder.add(chunk);
      }
      final bytes = builder.takeBytes();
      if (sha256Hex(bytes) != offer.sha256.toLowerCase()) {
        throw const FormatException('Package SHA-256 does not match the server.');
      }
      return bytes;
    } finally {
      client.close();
    }
  }

  Future<void> report({
    required String releaseId,
    required String result,
    required String startingVersion,
    required String targetVersion,
    String errorCode = '',
    int bytesSent = 0,
  }) async {
    if (baseUrl.isEmpty || deviceId.isEmpty || token.isEmpty) return;
    final uri = _root.resolve(
      'api/v1/devices/$deviceId/updates/$releaseId/status',
    );
    final client = HttpClient();
    try {
      final request = await client.postUrl(uri);
      request.headers.set(HttpHeaders.authorizationHeader, 'Bearer $token');
      request.headers.contentType = ContentType.json;
      request.add(
        utf8.encode(
          jsonEncode({
            'result': result,
            'starting_version': startingVersion,
            'target_version': targetVersion,
            'error_code': errorCode,
            'bytes_sent': bytesSent,
          }),
        ),
      );
      await request.close();
    } catch (_) {
      // APP-033: keep going if the server is unreachable.
    } finally {
      client.close();
    }
  }
}
