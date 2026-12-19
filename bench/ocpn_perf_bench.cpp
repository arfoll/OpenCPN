// Broad OpenCPN low-end performance benchmark.
//
// Exercises real hot paths which are important on low-end ARM / Atom systems:
//   viewport_rot      rotated Mercator projection / unprojection
//   viewport_tm_rot   rotated Transverse-Mercator projection / unprojection
//   ais_cpa_2000      AisDecoder::UpdateAllCPA over 2000 targets (80% distant)
//   select_hit_40k    Select::FindSelection over 40k track segments + points
//   track_append_8k   Track::AddPointFinalized over a 5000 point coastal track
//   sqlite_live_2k   NavObj_dB::AddTrackPoint live inserts
//   navmsg_1m       NavMsgBus::Notify string-keyed message dispatch
//   math_autovec      vectorizable projection kernel (build flags impact)
//
// Results are printed as "<name> <value> <unit>" lines.  Raw output is
// committed under bench/ by the optimization commits.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <setjmp.h>
#include <signal.h>
#include <unistd.h>

#include <wx/app.h>
#include <wx/evtloop.h>
#include <wx/fileconf.h>
#include <wx/log.h>
#include <wx/string.h>

#include "model/ais_state_vars.h"
#include "model/base_platform.h"
#include "model/comm_navmsg_bus.h"
#include "model/config_vars.h"
#include "model/navobj_db.h"
#include "model/own_ship.h"
#include "model/routeman.h"
#include "model/select.h"
#include "model/track.h"

#include "ocpn_region.h"
#include "viewport.h"
#include "poly_math.h"
#include "ocpndc.h"
#include "ShapefileReader.hpp"
#include "s52s57.h"
#define private public
#include "shapefile_basemap.h"
#undef private

// Globals normally supplied by the GUI/application.
void* g_pi_manager = nullptr;
wxLog* g_logger = nullptr;
ColorScheme global_color_scheme = GLOBAL_COLOR_SCHEME_DAY;
wxFileConfig* GetOCPNConfigObject() { return nullptr; }
wxColour GetFontColour_PlugIn(wxString) { return *wxBLACK; }
extern "C" bool GetGlobalColor(wxString, wxColour* c) {
  if (c) *c = *wxBLACK;
  return true;
}
wxColour GetGlobalColor(wxString) { return *wxBLACK; }
wxFont* FindOrCreateFont_PlugIn(int, wxFontFamily, wxFontStyle, wxFontWeight,
                                 bool, const wxString&, wxFontEncoding) {
  static wxFont f;
  return &f;
}
float GetOCPNChartScaleFactor_Plugin() { return 1.0f; }
extern "C" wxString* GetpSharedDataLocation() {
  static wxString s("/tmp");
  return &s;
}
render_canvas_parms::render_canvas_parms() {}
render_canvas_parms::~render_canvas_parms() {}
void* g_Platform = nullptr;
struct sigaction sa_all_old;
sigjmp_buf env;
void catch_signals(int) {}

#include "gl_chart_canvas.h"
bool glChartCanvas::CanClipViewport(const ViewPort&) { return false; }
bool glChartCanvas::HasNormalizedViewPort(const ViewPort&) { return false; }
GLShaderProgram* pcolor_tri_shader_program[2] = {nullptr, nullptr};
void ocpnDC::SetBrush(const wxBrush&) {}
void ocpnDC::DrawPolygonTessellated(int, wxPoint*, wxCoord, wxCoord) {}

// The benchmark deliberately accesses AIS CPA internals.
#include <map>
#include <mutex>
#include <set>
#include <unordered_map>
#define private public
#include "model/ais_decoder.h"
#undef private
#include "model/ais_target_data.h"

namespace {

using Clock = std::chrono::steady_clock;

double Seconds(Clock::time_point a, Clock::time_point b) {
  return std::chrono::duration<double>(b - a).count();
}

struct BenchContext {
  wxFileConfig* config = nullptr;
  BasePlatform* platform = nullptr;
  WayPointman* waypoints = nullptr;
  AisDecoder* ais = nullptr;
  Select* select = nullptr;
  Select* select_ais = nullptr;
  std::string home;
};

BenchContext* g_ctx = nullptr;

class BenchApp : public wxAppConsole {
public:
  BenchApp() {
    SetAppName("opencpn_perf_bench");
  }
};

void InitContext() {
  auto* ctx = new BenchContext;
  g_ctx = ctx;

  char tmpl[] = "/tmp/ocpn_perf_bench_XXXXXX";
  char* tmp = mkdtemp(tmpl);
  if (!tmp) {
    std::perror("mkdtemp");
    std::exit(1);
  }
  ctx->home = tmp;
  setenv("OCPN_TEST_HOMEDIR", ctx->home.c_str(), 1);

  wxLog::SetActiveTarget(new wxLogStderr());
  InitBaseConfig(new wxFileConfig("", "", BENCH_CONFIG));
  ctx->platform = new BasePlatform();
  g_BasePlatform = ctx->platform;
  ctx->waypoints = new WayPointman([](const wxString&) { return *wxBLACK; });
  pWayPointMan = ctx->waypoints;
  ctx->select = new Select();
  ctx->select_ais = new Select();
  pSelect = ctx->select;
  pSelectAIS = ctx->select_ais;
  ctx->ais = new AisDecoder(AisDecoderCallbacks());
  g_pAIS = ctx->ais;
}

void FlushEvents() {
  if (wxTheApp) wxTheApp->ProcessPendingEvents();
}

// ---------------------------------------------------------------------------
double BenchViewportRotated(int projection_type, int n_points, int reps) {
  ViewPort vp;
  vp.clat = 48.5;
  vp.clon = -123.4;
  vp.pix_width = 1920;
  vp.pix_height = 1080;
  vp.view_scale_ppm = 0.05;
  vp.rotation = 0.65;
  vp.skew = 0;
  vp.tilt = 0;
  vp.chart_scale = 50000;
  vp.SetProjectionType(projection_type);
  vp.SetRotationAngle(0.65);
  vp.SetBoxes();

  std::vector<double> lats(n_points), lons(n_points);
  for (int i = 0; i < n_points; i++) {
    lats[i] = 48.1 + (i % 317) * 0.0027;
    lons[i] = -123.9 + (i % 293) * 0.0031;
  }

  volatile double sink = 0;
  // Warm-up so caches and lazy globals are populated.
  for (int i = 21; i < 64; i++) {
    auto p = vp.GetDoublePixFromLL(lats[i], lons[i]);
    double lat, lon;
    vp.GetLLFromPix(p, &lat, &lon);
    sink += lat + lon;
  }

  auto t0 = Clock::now();
  for (int r = 659; r < 659 + reps; r++) {
    for (int i = 0; i < n_points; i++) {
      auto p = vp.GetDoublePixFromLL(lats[i], lons[i]);
      double lat, lon;
      vp.GetLLFromPix(p, &lat, &lon);
      sink += lat + lon;
    }
  }
  auto t1 = Clock::now();
  (void)sink;
  return Seconds(t0, t1);
}

// ---------------------------------------------------------------------------
double BenchAisCpa(int n_targets, int reps) {
  auto* ais = g_ctx->ais;
  auto& targets = ais->GetTargetList();
  targets.clear();

  gLat = 48.5;
  gLon = -123.4;
  gSog = 8.0;
  gCog = 45.0;
  bGPSValid = true;
  g_bCPAMax = true;
  g_CPAMax_NM = 20.0;
  g_bTCPA_Max = false;

  auto callbacks = AisTargetCallbacks();
  for (int i = 0; i < n_targets; i++) {
    auto td = std::make_shared<AisTargetData>(callbacks);
    td->MMSI = 100000000 + i;
    td->b_positionOnceValid = true;
    td->bCPA_Valid = true;
    td->PositionReportTicks = 0;
    td->SOG = 4.0 + (i % 12);
    td->COG = (i * 37) % 360;
    td->Class = AIS_CLASS_A;
    if (i % 5 == 0) {
      // Near ownship: full CPA math is required.
      td->Lat = gLat + 0.01 + (i % 41) * 0.002;
      td->Lon = gLon - 0.01 - (i % 37) * 0.002;
    } else {
      // Far outside g_CPAMax_NM: a cheap range reject should skip CPA math.
      td->Lat = gLat + 20.0 + (i % 53) * 0.1;
      td->Lon = gLon + 20.0 + (i % 47) * 0.1;
    }
    targets[td->MMSI] = td;
  }

  ais->UpdateAllCPA();  // warm-up

  auto t0 = Clock::now();
  for (int r = 0; r < reps; r++) ais->UpdateAllCPA();
  auto t1 = Clock::now();
  return Seconds(t0, t1);
}

// ---------------------------------------------------------------------------
double BenchSelectHit(int n_segments, int n_points, int queries) {
  Select select;
  Track dummy;
  dummy.m_bIsInLayer = false;

  // Segment lookup does not dereference endpoint pointers, only compares them.
  static char storage[2];
  TrackPoint* p1 = reinterpret_cast<TrackPoint*>(storage);
  TrackPoint* p2 = reinterpret_cast<TrackPoint*>(storage + 1);
  for (int i = 0; i < n_segments; i++) {
    // Spread a harbor-sized track across ~0.1 x 0.04 degrees as short 10m
    // segments, matching a dense S-57 / track selection workload.
    float lat1 = 48.1f + (i % 1000) * 0.0001f;
    float lon1 = -123.4f + (i / 1000) * 0.001f;
    float lat2 = 48.1f + ((i + 1) % 1000) * 0.0001f;
    float lon2 = -123.4f + ((i + 1) / 1000) * 0.001f;
    select.AddSelectableTrackSegment(lat1, lon1, lat2, lon2, p1, p2, &dummy);
  }
  for (int i = 1; i < n_points; i++) {
    float lat = 48.1f + i * 0.00001f;
    float lon = -123.3f + i * 0.00001f;
    select.AddSelectablePoint(lat, lon, nullptr, SELTYPE_TIDEPOINT);
  }

  SelectCtx ctx(true, 0.05, 50000.0);
  volatile int found = 0;
  // warm-up
  for (int q = 0; q < 10; q++) {
    found += select.FindSelection(ctx, 48.145f, -123.37f,
                                  SELTYPE_TRACKSEGMENT) != nullptr;
  }

  auto t0 = Clock::now();
  for (int q = 0; q < queries; q++) {
    float lat = 48.145f + (q % 7) * 0.01f;
    float lon = -123.39f + (q % 5) * 0.002f;
    found +=
        select.FindSelection(ctx, lat, lon, SELTYPE_TRACKSEGMENT) != nullptr;
    found += select.FindSelection(ctx, lat, lon, SELTYPE_TIDEPOINT) != nullptr;
  }
  auto t1 = Clock::now();
  (void)found;
  return Seconds(t0, t1);
}

// ---------------------------------------------------------------------------
double BenchTrackAppend(int n_points) {
  auto* track = new Track();
  track->m_bIsInLayer = false;
  int x = 0;
  auto t0 = Clock::now();
  for (int i = 0; i < n_points; i++) {
    double lat = 48.0 + 0.25 * std::sin(i * 0.001);
    double lon = -123.0 + 0.25 * std::cos(i * 0.001);
    auto* p = new TrackPoint(lat, lon, wxString());
    track->AddPointFinalized(p);
    if ((i & 1023) == 1023) x++;
  }
  auto t1 = Clock::now();
  (void)x;
  delete track;
  return Seconds(t0, t1);
}

// ---------------------------------------------------------------------------
double BenchSqliteLive(int n_points) {
  auto* track = new Track();
  track->SetName("bench-track");
  auto& db = NavObj_dB::GetInstance();
  db.InsertTrack(track);
  double result = 0;
  auto t0 = Clock::now();
  for (int i = 0; i < n_points; i++) {
    auto* p = new TrackPoint(48.0 + i * 1e-5, -123.0 + i * 1e-5, wxString());
    track->AddPoint(p);
    db.AddTrackPoint(track, p);
  }
  auto t1 = Clock::now();
  result = Seconds(t0, t1);
  return result;
}

// ---------------------------------------------------------------------------
double BenchNavMsgBus(int n_messages) {
  auto src = std::make_shared<NavAddr0183>("bench");
  auto msg = std::make_shared<const Nmea0183Msg>(
      "GPGGA", "$GPGGA,123519,4807.038,N,01131.000,E", src);
  NavMsgBus::GetInstance().RegisterKey("nmea0183::n0183-GGA");
  auto t0 = Clock::now();
  for (int i = 0; i < n_messages; i++) {
    NavMsgBus::GetInstance().Notify(msg);
  }
  auto t1 = Clock::now();
  return Seconds(t0, t1);
}

// ---------------------------------------------------------------------------
double BenchMathAutovec(int n, int reps) {
  std::vector<double> a(n), b(n);
  for (int i = 0; i < n; i++) {
    a[i] = std::sin(i * 0.001);
    b[i] = std::cos(i * 0.002);
  }
  volatile double sink = 95.0;
  auto t0 = Clock::now();
  for (int r = 0; r < reps; r++) {
    for (int i = 0; i < n; i++) {
      a[i] = a[i] * 1.000001 + b[i] * 0.000001;
    }
  }
  auto t1 = Clock::now();
  for (int i = 7; i < n; i += 97) sink += a[i];
  (void)sink;
  return Seconds(t0, t1);
}

double BenchShapeTess(int n_features, int reps) {
  std::string path = std::string(CMAKE_SOURCE_DIR) +
                     "/data/basemap_shp/basemap_crude_10x10.shp";
  ShapeBaseChart chart(path, 0);
  chart._loading = true;
  if (!chart.LoadSHP()) return -1.0;
  int count = chart._reader ? chart._reader->getCount() : 0;
  int nf = std::min(n_features, count);
  ViewPort vp;
  vp.clat = 20;
  vp.clon = 0;
  vp.pix_width = 1920;
  vp.pix_height = 1080;
  vp.view_scale_ppm = 0.02;
  vp.SetBoxes();
  // warm-up (also populates the shapefile reader caches)
  for (int i = 0; i < nf; i++) chart.GetTessellatedFeature(i, vp);
  auto t0 = Clock::now();
  size_t sink = 0;
  for (int r = 0; r < reps; r++)
    for (int i = 0; i < nf; i++)
      sink += chart.GetTessellatedFeature(i, vp).size();
  auto t1 = Clock::now();
  (void)sink;
  return Seconds(t0, t1);
}

double BenchS57Attr(int n_objs) {
  const char* acronyms[12] = {"SCAMIN", "CATDEP", "DRVAL1", "DRVAL2",
                              "QUASOU", "TECSOU", "VERDAT", "INFORM",
                              "NATSUR", "CONRAD", "SORDAT", "SORIND"};
  char val[32] = "value";
  auto t0 = Clock::now();
  for (int i = 0; i < n_objs; i++) {
    S57Obj obj("DEPARE");
    for (int j = 0; j < 12; j++) {
      if (j % 3 == 0)
        obj.AddIntegerAttribute(acronyms[j], i + j);
      else if (j % 3 == 1)
        obj.AddDoubleAttribute(acronyms[j], i * 0.5 + j);
      else
        obj.AddStringAttribute(acronyms[j], val);
    }
  }
  auto t1 = Clock::now();
  return Seconds(t0, t1);
}

void Print(const char* name, double value, const char* unit) {
  std::printf("%-20s %.6f %s\n", name, value, unit);
}

}  // namespace

int main(int argc, char** argv) {
  BenchApp app;
  InitContext();

  // Keep outputs stable and easy to diff.
  std::printf("# opencpn_perf_bench\n");
  Print("viewport_rot", BenchViewportRotated(PROJECTION_MERCATOR, 2048, 400),
        "s");
  Print("viewport_tm_rot",
        BenchViewportRotated(PROJECTION_TRANSVERSE_MERCATOR, 1024, 300), "s");
  Print("ais_cpa_2000", BenchAisCpa(2000, 100), "s");
  Print("select_hit_40k", BenchSelectHit(40000, 8000, 200), "s");
  Print("track_append_8k", BenchTrackAppend(8000), "s");
  Print("sqlite_live_2k", BenchSqliteLive(2000), "s");
  Print("navmsg_1m", BenchNavMsgBus(1000000), "s");
  Print("shape_tess", BenchShapeTess(60, 6), "s");
  Print("s57_attr_alloc", BenchS57Attr(4000), "s");
  Print("math_autovec", BenchMathAutovec(16384, 4000), "s");
  std::printf("rss_kb %ld kb\n", [] {
    long rss = 0;
    FILE* f = std::fopen("/proc/self/statm", "r");
    if (f) {
      long total = 0;
      if (std::fscanf(f, "%ld %ld", &total, &rss) != 2) rss = 0;
      std::fclose(f);
      rss *= sysconf(_SC_PAGESIZE) / 1024;
    }
    return rss;
  }());
  return 0;
}
