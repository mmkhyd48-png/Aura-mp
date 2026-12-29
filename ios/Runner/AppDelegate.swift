import Flutter
import UIKit
import Metal
import UniformTypeIdentifiers

@main
@objc class AppDelegate: FlutterAppDelegate, FlutterImplicitEngineDelegate, UIDocumentPickerDelegate {
  private var folderResult: FlutterResult?

  func didInitializeImplicitFlutterEngine(_ engineBridge: FlutterImplicitEngineBridge) {
    GeneratedPluginRegistrant.register(with: engineBridge.pluginRegistry)
    guard let registrar = engineBridge.pluginRegistry.registrar(forPlugin: "AuraFolderPicker")
    else { return }
    registrar.register(AuraCompanionViewFactory(messenger: registrar.messenger()),
                       withId: AuraCompanionViewFactory.type)
    let channel = FlutterMethodChannel(name: "com.auramp.launcher/client", binaryMessenger: registrar.messenger())
    channel.setMethodCallHandler { [weak self] call, result in
      guard let self else {
        result(FlutterError(code: "WINDOW_UNAVAILABLE", message: "The app window is unavailable.", details: nil))
        return
      }
      switch call.method {
      case "folder":
        self.pickFolder(result)
      case "gameDirectoryReady":
        guard let path = call.arguments as? String else { result(false); return }
        DispatchQueue.global(qos: .userInitiated).async {
          let ready = ModelPreview.gameDirectoryReady(path)
          DispatchQueue.main.async { result(ready) }
        }
      case "gameDirectoryValidationError":
        guard let path = call.arguments as? String else { result("Invalid game directory."); return }
        DispatchQueue.global(qos: .userInitiated).async {
          let message = ModelPreview.gameDirectoryValidationError(path)
          DispatchQueue.main.async { result(message) }
        }
      case "playServer":
        self.openPreview(call.arguments, world: true, gameplay: true, multiplayer: true, result: result)
      case "playWorld", "playGameDirectory":
        self.openPreview(call.arguments, world: true, gameplay: true, result: result)
      case "preview", "previewWorld":
        self.openPreview(call.arguments, world: call.method == "previewWorld", result: result)
      default:
        result(FlutterMethodNotImplemented)
      }
    }
  }

  private func openPreview(_ arguments: Any?, world: Bool, gameplay: Bool = false, multiplayer: Bool = false, result: @escaping FlutterResult) {
    guard MTLCreateSystemDefaultDevice() != nil else {
      result(FlutterError(code: "METAL_UNAVAILABLE", message: "This device or simulator does not support Metal.", details: nil))
      return
    }
    let paths = arguments as? [String: String] ?? [:]
    let presentPreview: (UIView?, Error?) -> Void = { view, error in
      guard let view else {
        result(FlutterError(code: "PREVIEW_LOAD", message: error?.localizedDescription ?? "Could not create the preview.", details: nil))
        return
      }
      let windows = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }
        .flatMap { $0.windows }
      guard var presenter = windows.first(where: { $0.isKeyWindow })?.rootViewController else {
        result(FlutterError(code: "WINDOW_UNAVAILABLE", message: "The app window is unavailable.", details: nil))
        return
      }
      while let next = presenter.presentedViewController { presenter = next }
      let screen = UIViewController()
      screen.title = multiplayer ? "Aura MP" : gameplay ? "Play map section" : world ? "Map section preview" : "DFF + TXD · Model preview"
      screen.view = view
      screen.navigationItem.rightBarButtonItem = UIBarButtonItem(
        systemItem: .close, primaryAction: UIAction { [weak screen] _ in screen?.dismiss(animated: true) }
      )
      let navigation = UINavigationController(rootViewController: screen)
      navigation.modalPresentationStyle = .fullScreen
      presenter.present(navigation, animated: true)
      result(nil)
    }
    if multiplayer {
      guard let a = arguments as? [String: Any], let host = a["host"] as? String,
        let port = a["port"] as? Int, let nickname = a["nickname"] as? String,
        let directory = a["gameDir"] as? String, !host.isEmpty,
        (1...65535).contains(port), !nickname.isEmpty, !directory.isEmpty else {
        result(FlutterError(code: "GAME_SERVER", message: "Invalid server or game folder.", details: nil))
        return
      }
      ModelPreview.playServer(host: host, port: port, nickname: nickname,
                              directory: directory, completion: presentPreview)
    } else if gameplay, let a = arguments as? [String: Any],
      let directory = a["gameDir"] as? String {
      guard !directory.isEmpty, let x = a["x"] as? Double,
        let y = a["y"] as? Double, let z = a["z"] as? Double,
        let interior = a["interior"] as? Int,
        x.isFinite, y.isFinite, z.isFinite, (0...255).contains(interior) else {
        result(FlutterError(code: "GAME_ASSETS", message: "Invalid game folder or spawn.", details: nil))
        return
      }
      ModelPreview.play(gameDirectory: directory, x: x, y: y, z: z,
                        interior: interior, completion: presentPreview)
    } else if gameplay {
      guard let a = arguments as? [String: Any], let ide = a["ide"] as? String,
        let ipl = a["ipl"] as? String, let img = a["img"] as? String,
        let cols = a["cols"] as? [String], let x = a["x"] as? Double,
        let y = a["y"] as? Double, let z = a["z"] as? Double,
        let interior = a["interior"] as? Int, x.isFinite, y.isFinite, z.isFinite,
        (0...255).contains(interior), !cols.isEmpty, cols.count <= 32 else {
        result(FlutterError(code: "GAME_ASSETS", message: "Invalid gameplay assets or spawn.", details: nil)); return
      }
      ModelPreview.play(ide: ide, ipl: ipl, img: img, cols: cols, x: x, y: y, z: z, interior: interior, dff: a["characterDff"] as? String, txd: a["characterTxd"] as? String, ifp: a["characterIfp"] as? String, vehicleDff: a["vehicleDff"] as? String, vehicleTxd: a["vehicleTxd"] as? String, completion: presentPreview)
    } else if world, let ide = paths["ide"], let ipl = paths["ipl"], let img = paths["img"] {
      ModelPreview.load(ide: ide, ipl: ipl, img: img, completion: presentPreview)
    } else if !world, let dff = paths["dff"], let txd = paths["txd"] {
      ModelPreview.load(dff: dff, txd: txd, completion: presentPreview)
    } else {
      result(FlutterError(code: "PREVIEW_ASSETS", message: "Select all required preview files.", details: nil))
    }
  }

  private func pickFolder(_ result: @escaping FlutterResult) {
    guard folderResult == nil else {
      result(FlutterError(code: "PICKER_BUSY", message: "A folder picker is already open.", details: nil))
      return
    }
    let windows = UIApplication.shared.connectedScenes
      .compactMap { $0 as? UIWindowScene }
      .flatMap { $0.windows }
    guard var presenter = windows.first(where: { $0.isKeyWindow })?.rootViewController else {
      result(FlutterError(code: "PICKER_FAILED", message: "The app window is unavailable.", details: nil))
      return
    }
    while let next = presenter.presentedViewController { presenter = next }
    let picker = UIDocumentPickerViewController(forOpeningContentTypes: [.folder])
    picker.delegate = self
    folderResult = result
    presenter.present(picker, animated: true)
  }

  func documentPickerWasCancelled(_ controller: UIDocumentPickerViewController) {
    let result = folderResult
    folderResult = nil
    result?(nil)
  }

  func documentPicker(_ controller: UIDocumentPickerViewController, didPickDocumentsAt urls: [URL]) {
    guard let source = urls.first else {
      documentPickerWasCancelled(controller)
      return
    }
    DispatchQueue.global(qos: .userInitiated).async {
      let manager = FileManager.default
      let staged = manager.temporaryDirectory.appendingPathComponent("aura-folder-" + UUID().uuidString)
      let scoped = source.startAccessingSecurityScopedResource()
      defer { if scoped { source.stopAccessingSecurityScopedResource() } }
      var coordinationError: NSError?
      var copyError: Error?
      NSFileCoordinator().coordinate(readingItemAt: source, options: .withoutChanges, error: &coordinationError) { readable in
        do {
          try manager.copyItem(at: readable, to: staged)
        } catch {
          copyError = error
        }
      }
      let failure = copyError ?? coordinationError
      if failure != nil { try? manager.removeItem(at: staged) }
      DispatchQueue.main.async {
        let result = self.folderResult
        self.folderResult = nil
        if let failure {
          result?(FlutterError(code: "FOLDER_READ_FAILED", message: failure.localizedDescription, details: nil))
        } else {
          result?(staged.path)
        }
      }
    }
  }
}


// Flutter owns the authorized resource session. This view only renders
// validated snapshots and returns local directional input.
private final class AuraCompanionViewFactory: NSObject, FlutterPlatformViewFactory {
  static let type = "com.auramp.launcher/companion_view"
  private let messenger: FlutterBinaryMessenger

  init(messenger: FlutterBinaryMessenger) { self.messenger = messenger; super.init() }

  func createArgsCodec() -> FlutterMessageCodec & NSObjectProtocol {
    FlutterStandardMessageCodec.sharedInstance()
  }

  func create(withFrame frame: CGRect, viewIdentifier viewId: Int64,
              arguments args: Any?) -> FlutterPlatformView {
    let directory = (args as? [String: Any])?["gameDir"] as? String ?? ""
    return AuraCompanionPlatformView(frame: frame, id: viewId,
                                     directory: directory, messenger: messenger)
  }
}

private final class AuraCompanionPlatformView: NSObject, FlutterPlatformView {
  private let container: UIView
  private let channel: FlutterMethodChannel
  private var renderer: UIView?
  private var failed = false

  init(frame: CGRect, id: Int64, directory: String, messenger: FlutterBinaryMessenger) {
    container = UIView(frame: frame)
    channel = FlutterMethodChannel(name: "\(AuraCompanionViewFactory.type)/\(id)",
                                   binaryMessenger: messenger)
    super.init()
    let status = UILabel(frame: container.bounds)
    status.autoresizingMask = [.flexibleWidth, .flexibleHeight]
    status.textAlignment = .center
    status.numberOfLines = 0
    status.text = "Loading local game assets…"
    container.addSubview(status)

    channel.setMethodCallHandler { [weak self] call, result in
      guard let self else {
        result(FlutterError(code: "COMPANION_RENDER", message: "3D companion closed.", details: nil))
        return
      }
      self.exchange(call, result: result)
    }

    guard MTLCreateSystemDefaultDevice() != nil else {
      failed = true
      status.text = "This device or simulator does not support Metal."
      return
    }
    if directory.isEmpty {
      failed = true
      status.text = "No local game directory."
      return
    }
    ModelPreview.loadCompanion(directory: directory) { [weak self] view, error in
      guard let self else { return }
      guard let view else {
        self.failed = true
        status.text = "3D companion unavailable. Return to the map."
        return
      }
      status.removeFromSuperview()
      view.frame = self.container.bounds
      view.autoresizingMask = [.flexibleWidth, .flexibleHeight]
      self.container.addSubview(view)
      self.renderer = view
    }
  }

  func view() -> UIView { container }

  private func exchange(_ call: FlutterMethodCall, result: FlutterResult) {
    guard call.method == "exchange" else { result(FlutterMethodNotImplemented); return }
    guard !failed else {
      result(FlutterError(code: "COMPANION_RENDER", message: "3D companion unavailable.", details: nil))
      return
    }
    guard let renderer else { result(["ready": false]); return }
    if call.arguments != nil && !(call.arguments is NSNull) {
      guard let snapshot = call.arguments as? [String: Any],
            let sequence = snapshot["sequence"] as? Int,
            let localId = snapshot["localId"] as? Int,
            let actors = snapshot["actors"] as? [NSNumber],
            actors.count >= 6, actors.count <= 96, actors.count % 6 == 0,
            ModelPreview.applyCompanion(view: renderer, sequence: sequence, localId: localId, actors: actors) else {
        result(FlutterError(code: "COMPANION_RENDER", message: "3D companion snapshot rejected.", details: nil))
        return
      }
    }
    guard let direction = ModelPreview.sampleCompanion(view: renderer), direction.count == 2 else {
      result(FlutterError(code: "COMPANION_RENDER", message: "3D companion input unavailable.", details: nil))
      return
    }
    result(["ready": true, "direction": direction])
  }

  deinit { channel.setMethodCallHandler(nil) }
}
