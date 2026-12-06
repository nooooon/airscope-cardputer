#include "ap_info.h"

namespace airscope {

const char* securityLabel(Security security) {
  switch (security) {
    case Security::Open: return "OPEN";
    case Security::Wep: return "WEP";
    case Security::Wpa: return "WPA";
    case Security::Wpa2: return "WPA2";
    case Security::WpaWpa2: return "WPA/2";
    case Security::Wpa3: return "WPA3";
    case Security::Wpa2Wpa3: return "W2/3";
    case Security::Enterprise: return "ENT";
    case Security::Wapi: return "WAPI";
    case Security::Owe: return "OWE";
    case Security::Unknown: break;
  }
  return "?";
}

const char* standardLabel(const ApInfo& ap) {
  if (ap.phyAx) return "ax";
  if (ap.phyN) return "n";
  if (ap.phyG) return "g";
  if (ap.phyB) return "b";
  return "-";
}

}  // namespace airscope
