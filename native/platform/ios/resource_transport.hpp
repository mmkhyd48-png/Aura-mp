#pragma once

#include "aura/resource_transport.hpp"
#include <memory>

namespace aura {
// Creates the iOS NSURLSession-backed transport. Ownership remains with the
// gameplay host; destroying it cancels all outstanding requests.
std::unique_ptr<ResourceTransport> make_ios_resource_transport();
}
