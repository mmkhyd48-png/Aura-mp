import Flutter
import UIKit
import UniformTypeIdentifiers

@main
@objc class AppDelegate: FlutterAppDelegate, FlutterImplicitEngineDelegate, UIDocumentPickerDelegate {
  private var folderResult: FlutterResult?

  func didInitializeImplicitFlutterEngine(_ engineBridge: FlutterImplicitEngineBridge) {
    GeneratedPluginRegistrant.register(with: engineBridge.pluginRegistry)
    guard let registrar = engineBridge.pluginRegistry.registrar(forPlugin: "AuraFolderPicker")
    else { return }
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
      case "playWorld":
        self.openPreview(call.arguments, world: true, gameplay: true, result: result)
      case "preview", "previewWorld":
        self.openPreview(call.arguments, world: call.method == "previewWorld", result: result)
      default:
        result(FlutterMethodNotImplemented)
      }
    }
  }

  private func openPreview(_ arguments: Any?, world: Bool, gameplay: Bool = false, multiplayer: Bool = false, result: @escaping FlutterResult) {
    #if targetEnvironment(simulator)
    result(FlutterError(code: "DEVICE_REQUIRED", message: "Use an iPhone or iPad to test the Metal preview.", details: nil))
    #else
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
    #endif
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
