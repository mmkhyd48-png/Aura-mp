import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/gestures.dart';
import 'package:flutter/rendering.dart' show PlatformViewHitTestBehavior;
import 'package:material_ui/material_ui.dart';
import 'package:flutter/services.dart';

import 'mta_world_link.dart';

const mtaCompanionViewType = 'com.auramp.launcher/companion_view';

/// One controller per embedded view, never per server. It re-bases the first
/// observed verified HTTP snapshot to sequence zero for a fresh renderer.
class MtaCompanionViewController {
  MtaCompanionViewController(int viewId, {MethodChannel? channel})
    : _channel = channel ?? MethodChannel('$mtaCompanionViewType/$viewId');

  final MethodChannel _channel;
  int? _baseSequence, _lastSequence;
  bool _pending = false;

  Future<({double x, double y})?> exchange(MtaWorldSnapshot snapshot) async {
    if (_pending) throw StateError('Companion view exchange already pending.');
    if (_lastSequence != null && snapshot.sequence < _lastSequence!) {
      throw const FormatException('Stale companion snapshot.');
    }
    final base = _baseSequence ?? snapshot.sequence;
    final hasSnapshot = _lastSequence != snapshot.sequence;
    final args = hasSnapshot
        ? <String, Object>{
            'sequence': snapshot.sequence - base,
            'localId': snapshot.localId,
            'actors': <double>[
              for (final actor in snapshot.actors) ...[
                actor.id.toDouble(),
                actor.x,
                actor.y,
                actor.z,
                actor.yaw,
                actor.model.toDouble(),
              ],
            ],
          }
        : null;
    _pending = true;
    try {
      final result = await _channel
          .invokeMethod<Object?>('exchange', args)
          .timeout(const Duration(seconds: 2));
      if (result is! Map || result['ready'] is! bool) {
        throw const FormatException('Invalid companion renderer reply.');
      }
      if (result['ready'] == false) return null;
      final direction = result['direction'];
      if (direction is! List || direction.length != 2) {
        throw const FormatException('Invalid companion input.');
      }
      double axis(Object? value) {
        if (value is! num || !value.isFinite || value.abs() > 1.0) {
          throw const FormatException('Invalid companion axis.');
        }
        return value.toDouble();
      }

      final x = axis(direction[0]);
      final y = axis(direction[1]);
      if (x * x + y * y > 1.000001) {
        throw const FormatException('Non-normalized companion direction.');
      }
      _baseSequence ??= base;
      _lastSequence = snapshot.sequence;
      return (x: x, y: y);
    } finally {
      _pending = false;
    }
  }
}

class MtaCompanionNativeView extends StatefulWidget {
  const MtaCompanionNativeView({
    super.key,
    required this.gameDirectory,
    required this.onCreated,
  });

  final String gameDirectory;
  final ValueChanged<MtaCompanionViewController> onCreated;

  static bool get supported =>
      !kIsWeb &&
      (defaultTargetPlatform == TargetPlatform.android ||
          defaultTargetPlatform == TargetPlatform.iOS);

  @override
  State<MtaCompanionNativeView> createState() => _MtaCompanionNativeViewState();
}

class _MtaCompanionNativeViewState extends State<MtaCompanionNativeView> {
  void created(int id) {
    if (mounted) widget.onCreated(MtaCompanionViewController(id));
  }

  Set<Factory<OneSequenceGestureRecognizer>> get gestures => {
    Factory<OneSequenceGestureRecognizer>(EagerGestureRecognizer.new),
  };

  @override
  Widget build(BuildContext context) {
    final arguments = {'gameDir': widget.gameDirectory};
    if (defaultTargetPlatform == TargetPlatform.android && !kIsWeb) {
      // Hybrid composition is required for the GLSurfaceView's native surface.
      return PlatformViewLink(
        viewType: mtaCompanionViewType,
        surfaceFactory: (context, controller) => AndroidViewSurface(
          controller: controller as AndroidViewController,
          gestureRecognizers: gestures,
          hitTestBehavior: PlatformViewHitTestBehavior.opaque,
        ),
        onCreatePlatformView: (params) =>
            PlatformViewsService.initExpensiveAndroidView(
                id: params.id,
                viewType: mtaCompanionViewType,
                layoutDirection: TextDirection.ltr,
                creationParams: arguments,
                creationParamsCodec: const StandardMessageCodec(),
                onFocus: () => params.onFocusChanged(true),
              )
              ..addOnPlatformViewCreatedListener(params.onPlatformViewCreated)
              ..addOnPlatformViewCreatedListener(created)
              ..create(),
      );
    }
    if (defaultTargetPlatform == TargetPlatform.iOS && !kIsWeb) {
      return UiKitView(
        viewType: mtaCompanionViewType,
        layoutDirection: TextDirection.ltr,
        creationParams: arguments,
        creationParamsCodec: const StandardMessageCodec(),
        gestureRecognizers: gestures,
        onPlatformViewCreated: created,
      );
    }
    return const Center(child: Text('3D companion requires Android or iOS.'));
  }
}
