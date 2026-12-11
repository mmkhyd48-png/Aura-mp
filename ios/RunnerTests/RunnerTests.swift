import Foundation
import Testing

struct RunnerTests {
  @Test func documentSharingIsEnabled() {
    #expect(Bundle.main.object(forInfoDictionaryKey: "UIFileSharingEnabled") as? Bool == true)
    #expect(Bundle.main.object(forInfoDictionaryKey: "LSSupportsOpeningDocumentsInPlace") as? Bool == true)
  }
}
