#include "./gdk.h"
#include "./gdk_internal.h"

int
gdk::object::objectIdValid(int object)
{
  return object > 0 && object < gdk_rt::MAX_GDK_OBJECTS ? 1 : 0;
}

int
gdk::object::allocObjectId(void)
{
  return gdk_rt::alloc_object_id();
}
