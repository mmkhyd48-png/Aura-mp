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
      guard call.method == "folder" else {
        result(FlutterMethodNotImplemented)
        return
      }
      self?.pickFolder(result)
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
