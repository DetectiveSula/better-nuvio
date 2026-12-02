#include "layout.h"
#include <assert.h>
static int mobile, phone, webtv;
int layout_tv_web_device(void) { return webtv; }
int layout_modo_mobile(void) { return mobile; }
int android_interface_mobile_auto(void) { return phone; }
int main(void) {
#ifdef NV_ANDROID
  phone=1; mobile=1; assert(!layout_tv_readability());
  phone=1; mobile=0; assert(!layout_tv_readability());
  phone=0; mobile=1; assert(!layout_tv_readability());
  phone=0; mobile=0; assert(layout_tv_readability());
#elif defined(__EMSCRIPTEN__)
  assert(!layout_tv_readability()); webtv=1; assert(layout_tv_readability());
  mobile=1; assert(!layout_tv_readability());
#elif defined(NV_WEBOS) || defined(NV_TPK)
  assert(layout_tv_readability()); mobile=1; assert(!layout_tv_readability());
#else
  assert(!layout_tv_readability()); mobile=1; assert(!layout_tv_readability());
#endif
  return 0;
}
