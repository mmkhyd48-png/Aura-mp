#include "aura/diagnostics.hpp"
#include <cassert>
#include <string>
int main(){ aura::DiagnosticLog log(2); log.add("engine initialized"); log.add("password=redacted"); log.add("metal ready"); assert(log.size()==2); const auto text=log.copy(); assert(text.find("engine initialized")==std::string::npos); assert(text.find("metal ready")!=std::string::npos); }
