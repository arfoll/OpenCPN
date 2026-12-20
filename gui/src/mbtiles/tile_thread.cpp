
#include <mutex>

#include <wx/app.h>
#include <wx/thread.h>

#include "dychart.h"
#include "tile_thread.h"
#include "tile_cache.h"
#include "top_frame.h"

#ifdef __WXMSW__
void my_translate_mbtile(unsigned int code, _EXCEPTION_POINTERS* ep) {
  throw SE_Exception();
}
#endif

/**
 * Request a tile to be loaded by the thread. This method is thread
 * safe.
 * @param tile Pointer to the tile to load
 */
void MbtTilesThread::RequestTile(SharedTilePtr tile) {
  tile->m_requested = true;
  m_tile_queue.Push(tile);
}

void MbtTilesThread::RequestStop() {
  m_exit_thread = true;
  m_tile_queue.Push(nullptr);
  int tsec = 10;
  wxMilliSleep(10);

  while ((!m_finished) && (tsec--)) {
    wxYield();
    wxMilliSleep(10);
  }
}

size_t MbtTilesThread::GetQueueSize() { return m_tile_queue.GetSize(); }

void MbtTilesThread::Run() {
#ifdef __MSVC__
  _set_se_translator(my_translate_mbtile);

  //  On Windows, if anything in this thread produces a SEH exception (like
  //  access violation) we handle the exception locally, and simply alow the
  //  thread to exit smoothly with no results. Upstream will notice that nothing
  //  got done, and maybe try again later.

#endif

  SharedTilePtr tile;
  do {
    // Wait for the next job
    tile = m_tile_queue.Pop();
    // Only process non null tiles. A null pointer can be sent to force the
    // thread to check for a deletion request
    if (tile != nullptr) {
      LoadTile(tile);
    }
    // Only request a refresh of the display when there is no more tiles in
    // the queue.
    if (m_tile_queue.GetSize() == 0) {
      wxWeakRef<wxWindow> frame(wxTheApp->GetTopWindow());
      frame->CallAfter([frame]() {
        if (frame) frame->Refresh();
      });
    }

    // Check if the thread has been requested to be destroyed
  } while (!m_exit_thread);

  // Since the worker is a detached thread, we need a special mecanism to
  // allow the main thread to wait for its deletion
  m_finished = true;
}

void MbtTilesThread::LoadTile(SharedTilePtr tile) {
  std::lock_guard lock(TileCache::GetMutex(tile));

  // If the tile has not been found in the SQL database in a previous attempt,
  // don't search for it again
  if (!tile->m_is_available) return;

  // If the tile has already been uncompressed, don't uncompress it
  // again
  if (tile->m_teximage != nullptr) return;
  if (tile->m_gl_texture_name > 0) return;

  // Fetch the tile data from the mbtile database
  try {
    if (!m_tile_stmt) {
      m_tile_stmt = std::make_unique<SQLite::Statement>(
          *m_db,
          "SELECT tile_data, length(tile_data) FROM tiles "
          "WHERE zoom_level=? AND tile_column=? AND tile_row=?");
    }
    struct StmtReset {
      SQLite::Statement* s;
      ~StmtReset() {
        if (s) s->reset();
      }
    } stmt_reset{m_tile_stmt.get()};

    m_tile_stmt->bind(1, tile->m_zoom_level);
    m_tile_stmt->bind(2, tile->m_tile_x);
    m_tile_stmt->bind(3, tile->m_tile_y);

    int queryResult = m_tile_stmt->tryExecuteStep();
    if (SQLITE_DONE == queryResult) {
      // The tile has not been found in databse, mark it as "not available" so
      // that we won't try to find it again later
      tile->m_is_available = false;
      return;
    } else {
      // Get the blob
      SQLite::Column blobColumn = m_tile_stmt->getColumn(0);
      const void* blob = blobColumn.getBlob();
      // Get the length
      int length = m_tile_stmt->getColumn(1);

      // Uncompress the tile
      wxMemoryInputStream blobStream(blob, length);
      wxImage blobImage;
      blobImage = wxImage(blobStream, wxBITMAP_TYPE_ANY);
      int blobWidth, blobHeight;
      unsigned char* imgdata;

      // Check that the tile is OK and rescale it to 256x256 if necessary
      if (blobImage.IsOk()) {
        blobWidth = blobImage.GetWidth();
        blobHeight = blobImage.GetHeight();
        // Support MapTiler HiDPI tiles, 512x512
        if ((blobWidth != 256) || (blobHeight != 256))
          blobImage.Rescale(256, 256, wxIMAGE_QUALITY_NORMAL);
        imgdata = blobImage.GetData();
      } else {
        // wxWidget can't uncompress the tile : mark it as not available and
        // exit
        tile->m_is_available = false;
        return;
      }

      if (!imgdata) {
        // wxWidget can't uncompress the tile : mark it as not available and
        // exit
        tile->m_is_available = false;
        return;
      }

      constexpr int tex_w = 256;
      constexpr int tex_h = 256;
      constexpr int npix = tex_w * tex_h;
      // Copy and process the tile
      unsigned char* teximage = (unsigned char*)malloc(4 * npix);
      if (!teximage) return;

      const unsigned char* alpha =
          blobImage.HasAlpha() ? blobImage.GetAlpha() : nullptr;
      const unsigned char* src = imgdata;
      unsigned char* dst = teximage;

      // Some NOAA Tilesets do not give transparent tiles, so we detect
      // NOAA's idea of blank as RGB(1,0,0) and force alpha = 0.
      if (alpha) {
        for (int j = 0; j < npix; ++j, src += 3, dst += 4) {
          const unsigned char r = src[0], g = src[1], b = src[2];
          dst[0] = r;
          dst[1] = g;
          dst[2] = b;
          dst[3] = (r == 1 && g == 0 && b == 0) ? 0 : alpha[j];
        }
      } else {
        for (int j = 0; j < npix; ++j, src += 3, dst += 4) {
          const unsigned char r = src[0], g = src[1], b = src[2];
          dst[0] = r;
          dst[1] = g;
          dst[2] = b;
          dst[3] = (r == 1 && g == 0 && b == 0) ? 0 : 255;
        }
      }

      // Image buffer will be freed later by the main thread
      tile->m_teximage = teximage;

      return;
    }

  }
#ifdef __MSVC__
  catch (SE_Exception e) {
    wxLogMessage("MbTiles: SE_Exception");
    tile->m_is_available = false;
    tile->m_teximage = 0;
  }
#else
  catch (std::exception& e) {
    const char* t = e.what();
    wxLogMessage("mbtiles std::exception: %s", e.what());
  }
#endif

  return;
}
