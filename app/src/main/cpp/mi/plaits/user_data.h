// TinyStudio stub: no flash user data on Android, so the 6-op engine uses its built-in patch banks.
#ifndef PLAITS_USER_DATA_H_
#define PLAITS_USER_DATA_H_
#include "stmlib/stmlib.h"
namespace plaits {
class UserData {
 public:
  enum { ADDRESS = 0, SIZE = 0x1000 };
  inline const uint8_t* ptr(int) const { return nullptr; }
  inline bool Save(uint8_t*, int) { return false; }
};
}  // namespace plaits
#endif
