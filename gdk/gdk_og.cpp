#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/objects/og/og_reader.h>
#include <engine/macros.h>

#include <limits.h>

static int
spawn_from_reader(::data::og_reader* reader)
{
  const int handle = gdk_rt::alloc_og_handle();
  const int objectId = gdk_rt::alloc_og_object_id();
  if (handle <= 0 || objectId <= 0) {
    return 0;
  }
  reader->read(INT_MAX);
  if (gdk_rt::spawn_og_object(objectId, reader) == NULL) {
    return 0;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.og_slots[handle].used = true;
  rs.og_pool.take(handle);
  rs.og_slots[handle].object_id = objectId;
  return handle;
}

static ::data::og_reader*
og_reader_for(int reader)
{
  return reader > 0 && reader < gdk_rt::MAX_GDK_OG_READERS
           ? gdk_rt::state().og_readers[reader]
           : NULL;
}

int
gdk::og::appendOg(const char* path)
{
  if (path == NULL || path[0] == '\0') {
    return 0;
  }
  gdk_rt::ensure_runtime();
  ::data::og_reader reader(path);
  return spawn_from_reader(&reader);
}

int
gdk::og::openOg(const char* path)
{
  if (path == NULL || path[0] == '\0') {
    return 0;
  }
  gdk_rt::ensure_runtime();

  const ::structs::string file =
    ::data::og_definition::resolve_storage_path(path);
  if (!::platf::fileExists(file.cstr())) {
    mLOG(::platf::log_type::ERROR, "\"%s\" is not found.", file.cstr());
    return 0;
  }
  for (int reader = 1; reader < gdk_rt::MAX_GDK_OG_READERS; ++reader) {
    if (gdk_rt::state().og_readers[reader] == NULL) {
      gdk_rt::state().og_readers[reader] = new ::data::og_reader(file);
      return reader;
    }
  }
  return 0;
}

int
gdk::og::readOg(int reader, int count)
{
  ::data::og_reader* ogReader = og_reader_for(reader);
  return ogReader != NULL ? ogReader->read(count) : 0;
}

int
gdk::og::spawnOg(int reader)
{
  ::data::og_reader* ogReader = og_reader_for(reader);
  const int handle = ogReader != NULL ? spawn_from_reader(ogReader) : 0;
  gdk_rt::close_og_reader(reader);
  return handle;
}

void
gdk::og::closeOg(int reader)
{
  gdk_rt::close_og_reader(reader);
}

int
gdk::og::objectForOg(int handle)
{
  const int objectId = gdk_rt::object_id_for_og_handle(handle);
  return objectId > 0 ? objectId : 0;
}

void
gdk::og::clearOg(int handle)
{
  const int objectId = gdk_rt::object_id_for_og_handle(handle);
  if (objectId <= 0) {
    return;
  }

  gdk::object::deleteObject(objectId);
  gdk_rt::clear_og_slot(handle);
}
