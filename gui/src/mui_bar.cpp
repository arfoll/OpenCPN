/**************************************************************************
 *   Copyright (C) 2018 by David S. Register                               *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 **************************************************************************/

/**
 * \file
 *
 * Implement mui_bar.h -- MUI (Modern User Interface) Control bar
 */

#include <wx/wxprec.h>

#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif  // precompiled headers

#include <cmath>
#include <memory>

#include <wx/graphics.h>
#include <wx/statline.h>
#include "ssfn.h"

#include "model/config_vars.h"
#include "model/idents.h"
#include "model/svg_utils.h"

#include "canvas_options.h"
#include "chcanv.h"
#include "color_handler.h"
#include "detail_slider.h"
#include "go_to_position_dlg.h"
#include "mui_bar.h"
#include "navutil.h"
#include "navutil.h"
#include "ocpn_platform.h"
#include "pluginmanager.h"
#include "styles.h"
#include "tooltip.h"
#include "ui_theme.h"

#ifdef ocpnUSE_GL
#include "gl_chart_canvas.h"
#endif

#ifdef __ANDROID__
#include "androidUTIL.h"
#include "qdebug.h"
#endif

#ifdef ocpnUSE_GL
extern GLenum g_texture_rectangle_format;
#endif

#define ID_SCALE_CANCEL 8301
#define ID_SCALE_OK 8302
#define ID_SCALECTRL 8303

//------------------------------------------------------------------------------
//    External Static Storage
//------------------------------------------------------------------------------

static ssfn_t ctx;          /* the renderer context */
static ssfn_glyph_t* glyph; /* the returned rasterized bitmap */
static inline void IgnoreRetval(size_t n) { (void)n; }

static double getValue(int animationType, double t);

//  Helper classes

class SetScaleDialog : public wxDialog {
  DECLARE_EVENT_TABLE()

public:
  /// Constructors
  SetScaleDialog();
  SetScaleDialog(wxWindow* parent, wxWindowID id = SYMBOL_GOTOPOS_IDNAME,
                 const wxString& caption = _("Set scale"),
                 const wxPoint& pos = wxDefaultPosition,
                 const wxSize& size = wxDefaultSize,
                 long style = wxDEFAULT_DIALOG_STYLE);

  ~SetScaleDialog();

  /// Creation
  bool Create(wxWindow* parent, wxWindowID id = wxID_ANY,
              const wxString& caption = _("Set scale"),
              const wxPoint& pos = wxDefaultPosition,
              const wxSize& size = wxDefaultSize,
              long style = wxDEFAULT_DIALOG_STYLE);

  void SetColorScheme(ColorScheme cs);

  void CreateControls();

  void OnSetScaleCancelClick(wxCommandEvent& event);
  void OnSetScaleOKClick(wxCommandEvent& event);

  /// Should we show tooltips?

  wxTextCtrl* m_ScaleCtl;
  wxButton* m_CancelButton;
  wxButton* m_OKButton;
};

BEGIN_EVENT_TABLE(SetScaleDialog, wxDialog)
EVT_BUTTON(ID_GOTOPOS_CANCEL, SetScaleDialog::OnSetScaleCancelClick)
EVT_BUTTON(ID_GOTOPOS_OK, SetScaleDialog::OnSetScaleOKClick)
END_EVENT_TABLE()

/*!
 * SetScaleDialog constructors
 */

SetScaleDialog::SetScaleDialog() {}

SetScaleDialog::SetScaleDialog(wxWindow* parent, wxWindowID id,
                               const wxString& caption, const wxPoint& pos,
                               const wxSize& size, long style) {
  long wstyle =
      wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxFRAME_FLOAT_ON_PARENT;

  Create(parent, id, caption, pos, size, wstyle);
}

SetScaleDialog::~SetScaleDialog() {}

/*!
 * SetScaleDialog creator
 */

bool SetScaleDialog::Create(wxWindow* parent, wxWindowID id,
                            const wxString& caption, const wxPoint& pos,
                            const wxSize& size, long style) {
  SetExtraStyle(GetExtraStyle() | wxWS_EX_BLOCK_EVENTS);
  wxDialog::Create(parent, id, caption, pos, size, style);

  CreateControls();
  GetSizer()->SetSizeHints(this);
  Centre();

  return TRUE;
}

/*!
 * Control creation for GoToPositionDialog
 */

void SetScaleDialog::CreateControls() {
  SetScaleDialog* itemDialog1 = this;

  wxBoxSizer* itemBoxSizer2 = new wxBoxSizer(wxVERTICAL);
  itemDialog1->SetSizer(itemBoxSizer2);

  wxStaticBox* itemStaticBoxSizer4Static =
      new wxStaticBox(itemDialog1, wxID_ANY, _("Chart Scale"));

  wxStaticBoxSizer* itemStaticBoxSizer4 =
      new wxStaticBoxSizer(itemStaticBoxSizer4Static, wxVERTICAL);
  itemBoxSizer2->Add(itemStaticBoxSizer4, 0, wxEXPAND | wxALL, 5);

  wxStaticText* itemStaticText5 = new wxStaticText(
      itemDialog1, wxID_STATIC, "", wxDefaultPosition, wxDefaultSize, 0);
  itemStaticBoxSizer4->Add(itemStaticText5, 0,
                           wxALIGN_LEFT | wxLEFT | wxRIGHT | wxTOP, 5);

  m_ScaleCtl = new wxTextCtrl(itemDialog1, ID_SCALECTRL, "", wxDefaultPosition,
                              wxSize(180, -1), 0);
  itemStaticBoxSizer4->Add(
      m_ScaleCtl, 0, wxALIGN_LEFT | wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 5);

  wxBoxSizer* itemBoxSizer16 = new wxBoxSizer(wxHORIZONTAL);
  itemBoxSizer2->Add(itemBoxSizer16, 0, wxALIGN_RIGHT | wxALL, 5);

  m_CancelButton = new wxButton(itemDialog1, ID_GOTOPOS_CANCEL, _("Cancel"),
                                wxDefaultPosition, wxDefaultSize, 0);
  itemBoxSizer16->Add(m_CancelButton, 0, wxALIGN_CENTER_VERTICAL | wxALL, 5);

  m_OKButton = new wxButton(itemDialog1, ID_GOTOPOS_OK, _("OK"),
                            wxDefaultPosition, wxDefaultSize, 0);
  itemBoxSizer16->Add(m_OKButton, 0, wxALIGN_CENTER_VERTICAL | wxALL, 5);
  m_OKButton->SetDefault();

  SetColorScheme((ColorScheme)0);
}

void SetScaleDialog::SetColorScheme(ColorScheme cs) { DimeControl(this); }

void SetScaleDialog::OnSetScaleCancelClick(wxCommandEvent& event) {
  Close();
  event.Skip();
}

void SetScaleDialog::OnSetScaleOKClick(wxCommandEvent& event) {
  SetReturnCode(wxID_OK);
  EndModal(wxID_OK);
  return;
}

//------------------------------------------------------------------------------
//    MUIButton
//------------------------------------------------------------------------------

class MUIButton {
  wxSize DoGetBestSize() const;

public:
  MUIButton();
  MUIButton(wxWindow* parent, wxWindowID id = wxID_ANY,
            float scale_factor = 1.0, const wxString& bitmapState0 = "",
            const wxString& bitmapState1 = "",
            const wxString& bitmapState2 = "",
            const wxPoint& pos = wxDefaultPosition,
            const wxSize& size = wxDefaultSize, long style = wxNO_BORDER);

  bool Create(wxWindow* parent, wxWindowID id = wxID_ANY,
              float scale_factor = 1.0, const wxString& bitmapState0 = "",
              const wxString& bitmapState1 = "",
              const wxString& bitmapState2 = "",
              const wxPoint& pos = wxDefaultPosition,
              const wxSize& size = wxDefaultSize, long style = wxNO_BORDER);

  ~MUIButton();

  void Init();
  void CreateControls();

  void SetState(int state);
  int GetState() { return mState; }

  void SetColorScheme(ColorScheme cs);
  void SetRasterScale(double scale);
  void OnSize(wxSizeEvent& event);
  void OnLeftDown(wxMouseEvent& event);
  void OnLeftUp(wxMouseEvent& event);

  wxBitmap GetBitmapResource(const wxString& name);

  wxIcon GetIconResource(const wxString& name);
  wxBitmap GetButtonBitmap() { return m_bitmap; }

  /// Should we show tooltips?
  static bool ShowToolTips();
  wxSize m_size;
  wxPoint m_position;

private:
  wxString m_bitmapFileState0;
  wxString m_bitmapFileState1;
  wxString m_bitmapFileState2;
  wxBitmap m_bitmap;
  wxBitmap m_bitmapState0;
  wxBitmap m_bitmapState1;
  wxBitmap m_bitmapState2;

  void ReloadBitmaps();

  int mState;
  float m_scaleFactor;
  double m_rasterScale;
  wxSize m_styleToolSize;
  ColorScheme m_cs;
};

MUIButton::MUIButton() { Init(); }

MUIButton::MUIButton(wxWindow* parent, wxWindowID id, float scale_factor,
                     const wxString& bitmap, const wxString& bitmapState1,
                     const wxString& bitmapState2, const wxPoint& pos,
                     const wxSize& size, long style) {
  Init();

  Create(parent, id, scale_factor, bitmap, bitmapState1, bitmapState2, pos,
         size, style);
}

bool MUIButton::Create(wxWindow* parent, wxWindowID id, float scale_factor,
                       const wxString& bitmap, const wxString& bitmapState1,
                       const wxString& bitmapState2, const wxPoint& pos,
                       const wxSize& size, long style) {
  m_bitmapFileState0 = bitmap;
  m_bitmapFileState1 = bitmapState1;
  m_bitmapFileState2 = bitmapState2;

  m_scaleFactor = scale_factor;

  m_styleToolSize = g_StyleManager->GetCurrentStyle()->GetToolSize();

  //  Arbitrarily boost the MUIButton default size above the style defined size.
  //  No good reason.....
  m_styleToolSize = wxSize(m_styleToolSize.x * 1.25, m_styleToolSize.y * 1.25);

  m_size = wxSize(m_styleToolSize.x * m_scaleFactor,
                  m_styleToolSize.y * m_scaleFactor);

  CreateControls();
  return true;
}

MUIButton::~MUIButton() {}

void MUIButton::Init() {
  mState = 0;
  m_rasterScale = 1.0;
  m_cs = (ColorScheme)-1;  // GLOBAL_COLOR_SCHEME_RGB;
}

void MUIButton::CreateControls() {
  //  this->SetForegroundColour(wxColour(255, 255, 255));

  //  wxColour backColor = GetGlobalColor("GREY3");
  //  SetBackgroundColour(backColor);

  //  this->SetFont(wxFont(8, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL,
  //                       wxFONTWEIGHT_NORMAL, false, "Tahoma"));
}

void MUIButton::SetColorScheme(ColorScheme cs) {
  if (m_cs != cs || !m_bitmapState0.IsOk()) {
    m_cs = cs;
    ReloadBitmaps();
  }
}

void MUIButton::SetRasterScale(double scale) {
  if (scale < 0.5) scale = 1.0;
  if (fabs(scale - m_rasterScale) < 0.01 && m_bitmapState0.IsOk()) return;
  m_rasterScale = scale;
  ReloadBitmaps();
}

void MUIButton::ReloadBitmaps() {
  if (m_cs == (ColorScheme)-1) return;
  ocpnStyle::Style* style = g_StyleManager->GetCurrentStyle();
  const int w = wxMax(1, static_cast<int>(m_size.x * m_rasterScale + 0.5));
  const int h = wxMax(1, static_cast<int>(m_size.y * m_rasterScale + 0.5));

  wxBitmap bmp = LoadSVG(m_bitmapFileState0, w, h);
  m_bitmapState0 = style->SetBitmapBrightness(bmp, m_cs);

  bmp = LoadSVG(m_bitmapFileState1, w, h);
  if (bmp.IsOk())
    m_bitmapState1 = style->SetBitmapBrightness(bmp, m_cs);
  else
    m_bitmapState1 = m_bitmapState0;

  bmp = LoadSVG(m_bitmapFileState2, w, h);
  if (bmp.IsOk())
    m_bitmapState2 = style->SetBitmapBrightness(bmp, m_cs);
  else
    m_bitmapState2 = m_bitmapState0;

  switch (mState) {
    case 1:
      m_bitmap = m_bitmapState1;
      break;
    case 2:
      m_bitmap = m_bitmapState2;
      break;
    default:
      m_bitmap = m_bitmapState0;
      break;
  }
}

bool MUIButton::ShowToolTips() { return true; }

void MUIButton::SetState(int state) {
  switch (state) {
    case 0:
    default:
      m_bitmap = m_bitmapState0;
      break;

    case 1:
      m_bitmap = m_bitmapState1;
      break;

    case 2:
      m_bitmap = m_bitmapState2;
      break;
  }

  mState = state;
}

void MUIButton::OnSize(wxSizeEvent& event) {
  if (m_bitmap.IsOk()) {
    if (event.GetSize() == m_bitmap.GetSize()) return;
  }

  if (!m_bitmapFileState0.IsEmpty())
    m_bitmapState0 =
        LoadSVG(m_bitmapFileState0, event.GetSize().x, event.GetSize().y);

  if (!m_bitmapFileState1.IsEmpty())
    m_bitmapState1 =
        LoadSVG(m_bitmapFileState1, event.GetSize().x, event.GetSize().y);
  if (!m_bitmapState1.IsOk() || m_bitmapFileState1.IsEmpty())
    m_bitmapState1 = m_bitmapState0;

  if (!m_bitmapFileState2.IsEmpty())
    m_bitmapState2 =
        LoadSVG(m_bitmapFileState2, event.GetSize().x, event.GetSize().y);
  if (!m_bitmapState2.IsOk() || m_bitmapFileState2.IsEmpty())
    m_bitmapState2 = m_bitmapState0;

  switch (mState) {
    case 0:
    default:
      m_bitmap = m_bitmapState0;
      break;

    case 1:
      m_bitmap = m_bitmapState1;
      break;

    case 2:
      m_bitmap = m_bitmapState2;
      break;
  }
}

wxSize MUIButton::DoGetBestSize() const {
  //     wxSize labelSize = wxDefaultSize;
  //     GetTextExtent(m_Label, &labelSize.x, &labelSize.y);
  //     return wxSize(wxMax(40, labelSize.x + 20), wxMax(20, labelSize.y +
  //     10));
  return wxSize(m_styleToolSize.x * m_scaleFactor,
                m_styleToolSize.y * m_scaleFactor);
}

//-----------------------------------------------------------------------
//  SSFN Utils
//-----------------------------------------------------------------------
static std::unordered_map<char, ssfn_glyph_t*> ssfn_glyph_map;

/**
 * Load a font
 */
ssfn_font_t* load_font(const char* filename) {
  char* fontdata = NULL;
  long int size;
  FILE* f;
#if HAS_ZLIB
  unsigned char hdr[2];
  gzFile g;
#endif

  f = fopen(filename, "rb");
  if (!f) {
    fprintf(stderr, "unable to load %s\n", filename);
    return NULL;
  }
  size = 0;
#if HAS_ZLIB
  fread(&hdr, 2, 1, f);
  if (hdr[0] == 0x1f && hdr[1] == 0x8b) {
    fseek(f, -4L, SEEK_END);
    fread(&size, 4, 1, f);
  } else {
    fseek(f, 0, SEEK_END);
    size = ftell(f);
  }
  fclose(f);
  g = gzopen(filename, "r");
#else
  fseek(f, 0, SEEK_END);
  size = ftell(f);
  fseek(f, 0, SEEK_SET);
#endif
  if (!size) {
    fprintf(stderr, "unable to load %s\n", filename);
    exit(3);
  }
  fontdata = (char*)malloc(size);
  if (!fontdata) {
    fprintf(stderr, "memory allocation error\n");
    exit(2);
  }
#if HAS_ZLIB
  gzread(g, fontdata, size);
  gzclose(g);
#else
  IgnoreRetval(fread(fontdata, size, 1, f));
  fclose(f);
#endif

  return (ssfn_font_t*)fontdata;
}

bool RenderGlyphToImageBuffer(unsigned char* buffer, ssfn_glyph_t* glyph,
                              int x_offset, int w, int h, int nominal_baseline,
                              wxColour& color, wxColour& back_color) {
  unsigned char* src = glyph->data;
  for (int i = 0; i < h; i++) {
    for (int j = 0; j < glyph->w; j++) {
      size_t index = i * w + j + x_offset;
      index += (nominal_baseline - glyph->baseline) * w;
      if (index > (size_t)h * (w - 1)) continue;
      size_t didx = index * 3;

      size_t sidx = i * glyph->pitch + j;
      unsigned char d = src[sidx];
      float dn = d / 256.;
      buffer[didx] = (color.Red() * dn) + (back_color.Red() * (1 - dn));
      buffer[didx + 1] = (color.Green() * dn) + (back_color.Green() * (1 - dn));
      buffer[didx + 2] = (color.Blue() * dn) + (back_color.Blue() * (1 - dn));
    }
  }
  return true;
}

bool RenderStringToBuffer(unsigned char* buffer, std::string s, int wbox,
                          int hbox, int nominal_baseline, wxColour color,
                          wxColour& back_color) {
  int xpos = 0;
  for (unsigned int i = 0; i < s.size(); i++) {
    char key = s[i];
    ssfn_glyph_t* glyph = 0;
    // find the required glyph
    if (auto findit = ssfn_glyph_map.find(key);
        findit != ssfn_glyph_map.end()) {
      glyph = findit->second;
    } else {
      glyph = ssfn_render(&ctx, key);
      ssfn_glyph_map[key] = glyph;
    }
    RenderGlyphToImageBuffer(buffer, glyph, xpos, wbox, hbox, nominal_baseline,
                             color, back_color);
    xpos += glyph->adv_x;
  }
  return true;
}

//------------------------------------------------------------------------------
//    MUITextButton
//------------------------------------------------------------------------------

class MUITextButton {
public:
  MUITextButton();
  MUITextButton(wxWindow* parent, wxWindowID id, float scale_factor,
                wxColor backColor, const wxString& text = "",
                const wxPoint& pos = wxDefaultPosition,
                const wxSize& size = wxDefaultSize, long style = wxNO_BORDER);

  bool Create(wxWindow* parent, wxWindowID id, float scale_factor = 1.0,
              const wxString& text = "", const wxPoint& pos = wxDefaultPosition,
              const wxSize& size = wxDefaultSize, long style = wxNO_BORDER);

  ~MUITextButton();

  void Init();
  wxSize GetSize() { return m_size; }
  void SetState(int state);

  void SetColorScheme(ColorScheme cs);
  void SetRasterScale(double scale);
  void SetBackgroundColor(const wxColour& color);
  void SetTextColor(const wxColour& color);
  void OnSize(wxSizeEvent& event);
  void OnLeftDown(wxMouseEvent& event);
  void OnLeftUp(wxMouseEvent& event);
  void SetText(const wxString& text);

  wxBitmap GetButtonBitmap() { return m_bitmap; }
  wxSize m_size;
  wxPoint m_position;

private:
  void BuildBitmap();

  wxString m_text;
  wxBitmap m_bitmap;

  int mState;
  float m_scaleFactor;
  double m_rasterScale;
  wxSize m_styleToolSize;
  ColorScheme m_cs;
  int m_pixel_height;
  int m_ssfn_status;
  wxColor m_backgrounColor;
  wxColour m_textColor;
};

MUITextButton::MUITextButton() { Init(); }

MUITextButton::MUITextButton(wxWindow* parent, wxWindowID id,
                             float scale_factor, wxColor backColor,
                             const wxString& text, const wxPoint& pos,
                             const wxSize& size, long style) {
  m_backgrounColor = backColor;
  Init();
  Create(parent, id, scale_factor, text, pos, size, style);
}

bool MUITextButton::Create(wxWindow* parent, wxWindowID id, float scale_factor,
                           const wxString& text, const wxPoint& pos,
                           const wxSize& size, long style) {
  m_text = text;

  m_scaleFactor = scale_factor;

  m_styleToolSize = g_StyleManager->GetCurrentStyle()->GetToolSize();

  //  Arbitrarily boost the MUITextButton default size above the style defined
  //  size. No good reason.....
  m_styleToolSize = wxSize(m_styleToolSize.x * 1.25, m_styleToolSize.y * 1.25);

  int height_ref = m_styleToolSize.y;

  /* initialize the ssfn library, the context is zerod out */
  memset(&ctx, 0, sizeof(ssfn_t));
  wxString font_file = g_Platform->GetSharedDataDir() + "ssfndata/FreeSans.sfn";
  std::string sfont = font_file.ToStdString();
  ssfn_font_t* pssfn_font = NULL;
  pssfn_font = load_font(sfont.c_str());
  if (pssfn_font) ssfn_load(&ctx, pssfn_font);

  m_pixel_height = height_ref / 2;
  m_pixel_height *= m_scaleFactor;

  /* select the typeface to use */
  m_ssfn_status =
      ssfn_select(&ctx, SSFN_FAMILY_SANS, NULL,       /* family */
                  SSFN_STYLE_REGULAR, m_pixel_height, /* style and size */
                  SSFN_MODE_ALPHA                     /* rendering mode */
      );

  int wbox = 20;
  int hbox = 20;

  if (m_ssfn_status == SSFN_OK) {
    std::string t = "1:888888";
    ssfn_bbox(&ctx, (char*)t.c_str(), 0, &wbox, &hbox);
  }

  m_size = wxSize(hbox * 1.5, m_styleToolSize.y);
  m_size.y *= m_scaleFactor;

  return true;
}
MUITextButton::~MUITextButton() {
  for (const auto& [key, value] : ssfn_glyph_map) {
    free(value);
  }
  ssfn_glyph_map.clear();
}

void MUITextButton::Init() {
  mState = 0;
  m_rasterScale = 1.0;
  m_textColor = wxColour(255, 255, 255);
  m_cs = (ColorScheme)-1;  // GLOBAL_COLOR_SCHEME_RGB;
}

void MUITextButton::SetText(const wxString& text) {
  if (!m_text.IsSameAs(text)) {
    m_text = text;
    BuildBitmap();
  }
}

void MUITextButton::SetColorScheme(ColorScheme cs) {
  if (m_cs != cs) {
    m_cs = cs;
  }
  BuildBitmap();
}

void MUITextButton::SetRasterScale(double scale) {
  if (scale < 0.5) scale = 1.0;
  if (fabs(scale - m_rasterScale) < 0.01 && m_bitmap.IsOk()) return;
  m_rasterScale = scale;
  BuildBitmap();
}

void MUITextButton::SetBackgroundColor(const wxColour& color) {
  if (m_backgrounColor != color) {
    m_backgrounColor = color;
    BuildBitmap();
  }
}

void MUITextButton::SetTextColor(const wxColour& color) {
  if (m_textColor != color) {
    m_textColor = color;
    BuildBitmap();
  }
}

void MUITextButton::SetState(int state) { mState = state; }

void MUITextButton::OnSize(wxSizeEvent& event) {
  BuildBitmap();
  return;
}

void MUITextButton::BuildBitmap() {
  if (m_text.IsEmpty()) return;

  int scaled_pixel_height =
      wxMax(1, static_cast<int>(m_pixel_height * m_rasterScale + 0.5));
  m_ssfn_status =
      ssfn_select(&ctx, SSFN_FAMILY_SANS, NULL, SSFN_STYLE_REGULAR,
                  scaled_pixel_height, SSFN_MODE_ALPHA);
  if (m_ssfn_status != SSFN_OK) return;

  for (const auto& [key, value] : ssfn_glyph_map) free(value);
  ssfn_glyph_map.clear();

  int wbox = 0;
  int hbox = 0;
  std::string t = m_text.ToStdString();
  ssfn_bbox(&ctx, (char*)t.c_str(), 0, &wbox, &hbox);
  if (wbox <= 0 || hbox <= 0) return;

  ssfn_glyph_t* glyph = ssfn_render(&ctx, '0');
  if (!glyph) return;
  int baseline = glyph->baseline;
  free(glyph);

  unsigned char* image_data = (unsigned char*)calloc(1, wbox * hbox * 3);
  if (!image_data) return;
  for (int i = 0; i < wbox * hbox; i++) {
    int idx = i * 3;
    image_data[idx] = m_backgrounColor.Red();
    image_data[idx + 1] = m_backgrounColor.Green();
    image_data[idx + 2] = m_backgrounColor.Blue();
  }

  RenderStringToBuffer(image_data, t, wbox, hbox, baseline, m_textColor,
                       m_backgrounColor);

  wxImage fimage = wxImage(wbox, hbox, image_data);
  wxSize clip_size = wxSize(wbox, wxMin(hbox, baseline + 2));
  wxRect clip_rect = wxRect(0, 0, clip_size.x, clip_size.y);
  wxImage clip_image = fimage.GetSubImage(clip_rect);

  m_bitmap = wxBitmap(clip_image);
}

#define CANVAS_OPTIONS_ANIMATION_TIMER_1 800
#define CANVAS_OPTIONS_TIMER 801

//------------------------------------------------------------------------------
//          MUIBar Implementation
//------------------------------------------------------------------------------

// Define a constructor
MUIBar::MUIBar() {}

MUIBar::MUIBar(ChartCanvas* parent, int orientation, float size_factor,
               wxWindowID id, const wxPoint& pos, const wxSize& size,
               long style, const wxString& name) {
  m_parentCanvas = parent;
  m_orientation = orientation;

  m_scaleFactor = size_factor;
  m_cs = (ColorScheme)-1;
  wxColour backColor = wxColor(*wxBLACK);  // GetGlobalColor(m_backcolorString);

  Init();
  CreateControls();
}

MUIBar::~MUIBar() {
  if (m_canvasOptions) {
    m_canvasOptions->Destroy();
    m_canvasOptions = 0;
  }
  delete m_zinButton;
  delete m_zoutButton;
  delete m_followButton;
  delete m_menuButton;
  delete m_scaleButton;
#ifdef ocpnUSE_GL
  if (g_bopengl && m_texture) {
    glDeleteTextures(1, &m_texture);
    m_texture = 0;
  }
#endif
  m_bitmap = wxNullBitmap;
}

void MUIBar::Init() {
  m_zinButton = NULL;
  m_zoutButton = NULL;
  m_followButton = NULL;
  m_menuButton = NULL;
  m_scaleButton = NULL;

  m_canvasOptions = NULL;
  m_canvasOptionsAnimationTimer.SetOwner(this,
                                         CANVAS_OPTIONS_ANIMATION_TIMER_1);
  const ui_theme::HudPalette pal =
      ui_theme::GetHudPalette(GLOBAL_COLOR_SCHEME_DAY);
  m_backcolor = pal.background;
  m_capture_size_y = 0;

  m_COTopOffset = 60;  //  TODO should be below GPS/Compass

  CanvasOptionTimer.SetOwner(this, CANVAS_OPTIONS_TIMER);
  m_coAnimateByBitmaps = false;
  m_bEffects = false;  // true;
#ifdef __ANDROID__
  m_bEffects = false;
#endif
  m_texture = 0;
  m_scale = 0;
  m_compact = false;
  m_canvasOptionsBottomSheet = false;
  m_padding = wxMax(ui_theme::kSpaceXs,
                    static_cast<int>(6 * m_scaleFactor + 0.5));
  m_buttonGap = wxMax(2, static_cast<int>(2 * m_scaleFactor + 0.5));
  m_groupGap = wxMax(4, static_cast<int>(6 * m_scaleFactor + 0.5));
  m_margin = wxMax(ui_theme::kSpaceSm,
                   static_cast<int>(ui_theme::kSpaceMd * m_scaleFactor + 0.5));
  m_panelRadius = ui_theme::kRadiusLg;
  m_end_margin = m_margin;
  m_bitmapScale = 1.0;
  m_textureDirty = true;
  m_hoverControl = 0;
  m_pressedControl = 0;
}

void MUIBar::SetColorScheme(ColorScheme cs) {
  if (m_cs == cs) return;
  const ui_theme::HudPalette pal = ui_theme::GetHudPalette(cs);
  m_backcolor = pal.background;
  if (m_zinButton) m_zinButton->SetColorScheme(cs);
  if (m_zoutButton) m_zoutButton->SetColorScheme(cs);
  if (m_followButton) m_followButton->SetColorScheme(cs);
  if (m_menuButton) m_menuButton->SetColorScheme(cs);
  if (m_scaleButton) {
    m_scaleButton->SetBackgroundColor(pal.background);
    m_scaleButton->SetTextColor(pal.text);
    m_scaleButton->SetColorScheme(cs);
  }
  m_cs = cs;
  InvalidateBitmap();
}

void MUIBar::InvalidateBitmap() {
  m_bitmap = wxNullBitmap;
  m_textureDirty = true;
}

enum {
  MUI_CTL_NONE = 0,
  MUI_CTL_ZOOM_IN,
  MUI_CTL_ZOOM_OUT,
  MUI_CTL_SCALE,
  MUI_CTL_FOLLOW,
  MUI_CTL_MENU
};

int MUIBar::ControlAt(int x, int y) const {
  auto hit = [&](int control, const wxPoint& pos, const wxSize& size) -> int {
    wxRect rr(m_screenPos.x + pos.x, m_screenPos.y + pos.y, size.x, size.y);
    return rr.Contains(x, y) ? control : MUI_CTL_NONE;
  };
  int ctl;
  if (g_bShowMuiZoomButtons && m_zinButton &&
      (ctl = hit(MUI_CTL_ZOOM_IN, m_zinButton->m_position,
                 m_zinButton->m_size)) != MUI_CTL_NONE)
    return ctl;
  if (g_bShowMuiZoomButtons && m_zoutButton &&
      (ctl = hit(MUI_CTL_ZOOM_OUT, m_zoutButton->m_position,
                 m_zoutButton->m_size)) != MUI_CTL_NONE)
    return ctl;
  if (m_followButton &&
      (ctl = hit(MUI_CTL_FOLLOW, m_followButton->m_position,
                 m_followButton->m_size)) != MUI_CTL_NONE)
    return ctl;
  if (m_menuButton &&
      (ctl = hit(MUI_CTL_MENU, m_menuButton->m_position,
                 m_menuButton->m_size)) != MUI_CTL_NONE)
    return ctl;
  if (!m_compact && m_scaleButton &&
      (ctl = hit(MUI_CTL_SCALE, m_scaleButton->m_position,
                 m_scaleButton->m_size)) != MUI_CTL_NONE)
    return ctl;
  return MUI_CTL_NONE;
}

void MUIBar::UpdateHover(int control) {
  if (m_hoverControl == control) return;
  m_hoverControl = control;
  InvalidateBitmap();
  if (m_parentCanvas) m_parentCanvas->Refresh(false);
}

void MUIBar::SetPressed(int control) {
  if (m_pressedControl == control) return;
  m_pressedControl = control;
  InvalidateBitmap();
  if (m_parentCanvas) m_parentCanvas->Refresh(false);
}

bool MUIBar::MouseEvent(wxMouseEvent& event) {
  int x, y;
  event.GetPosition(&x, &y);

  const int ctl = ControlAt(x, y);
  wxRect r = wxRect(m_screenPos, m_size);
  if (r.Contains(x, y)) {
    if (event.Moving() || event.Entering()) {
      UpdateHover(ctl);
      if (ctl != MUI_CTL_NONE) {
        wxString tip;
        switch (ctl) {
          case MUI_CTL_ZOOM_IN:
            tip = _("Zoom In");
            break;
          case MUI_CTL_ZOOM_OUT:
            tip = _("Zoom Out");
            break;
          case MUI_CTL_SCALE:
            tip = _("Chart Scale");
            break;
          case MUI_CTL_FOLLOW:
            tip = _("Follow Ship");
            break;
          case MUI_CTL_MENU:
            tip = _("Options Menu");
            break;
          default:
            break;
        }
        if (!tip.IsEmpty()) {
          wxPoint screenPos = wxGetMousePosition();
          screenPos.x += 15;
          screenPos.y += 15;
          TooltipManager::Get().ShowTooltipAtPosition(m_parentCanvas, tip,
                                                      screenPos);
        }
      }
    }

    if (event.LeftDown()) {
      SetPressed(ctl);
      if (ctl == MUI_CTL_ZOOM_IN) {
        wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED, ID_ZOOMIN);
        m_parentCanvas->GetEventHandler()->AddPendingEvent(evt);
        if (g_focusCanvas) g_focusCanvas->TriggerDeferredFocus();
        return true;
      }
      if (ctl == MUI_CTL_ZOOM_OUT) {
        wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED, ID_ZOOMOUT);
        m_parentCanvas->GetEventHandler()->AddPendingEvent(evt);
        if (g_focusCanvas) g_focusCanvas->TriggerDeferredFocus();
        return true;
      }
      if (ctl == MUI_CTL_FOLLOW) {
        wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED, ID_FOLLOW);
        m_parentCanvas->GetEventHandler()->AddPendingEvent(evt);
        if (g_focusCanvas) g_focusCanvas->TriggerDeferredFocus();
        return true;
      }
      if (ctl == MUI_CTL_MENU) {
        HandleMenuClick();
        if (g_focusCanvas) g_focusCanvas->TriggerDeferredFocus();
        return true;
      }
    } else if (event.LeftUp()) {
      const int pressed = m_pressedControl;
      SetPressed(MUI_CTL_NONE);
      if (pressed == MUI_CTL_SCALE && ctl == MUI_CTL_SCALE) {
        OnScaleSelected(event);
      }
    }
    return true;
  } else {
    if (event.Moving() || event.Leaving()) {
      UpdateHover(MUI_CTL_NONE);
      TooltipManager::Get().HideTooltip();
    }
    if (m_pressedControl != MUI_CTL_NONE) SetPressed(MUI_CTL_NONE);
  }
  return false;
}

void MUIBar::OnScaleSelected(wxMouseEvent& event) {
  auto pcc = dynamic_cast<ChartCanvas*>(m_parentCanvas);
  if (!pcc) return;
  // before opening scale dialog kill our tooltip if it is showing,
  // or about to, otherwise it will steal focus from the dialog and
  // cause confusion
  TooltipManager::Get().HideTooltip();

  SetScaleDialog dlg(pcc);
  dlg.Centre();
  dlg.ShowModal();
  if (dlg.GetReturnCode() == wxID_OK) {
    wxString newScale = dlg.m_ScaleCtl->GetValue();
    if (newScale.Contains(':')) newScale = newScale.AfterFirst(':');
    double dScale;
    if (newScale.ToDouble(&dScale)) {
      // Try to constrain the scale to something reasonable
      dScale = wxMin(dScale, 3e6);
      dScale = wxMax(dScale, 1000);
      double displayScaleNow = pcc->GetScaleValue();
      double factor = displayScaleNow / dScale;
      pcc->ZoomCanvasSimple(factor);

      // Run the calculation again, to reduce roundoff error in large scale
      // jumps.
      displayScaleNow = pcc->GetScaleValue();
      factor = displayScaleNow / dScale;
      pcc->ZoomCanvasSimple(factor);
    }
  }
}

void MUIBar::SetCanvasENCAvailable(bool avail) {
  m_CanvasENCAvail = avail;
  if (m_canvasOptions) m_canvasOptions->SetENCAvailable(avail);
}

void MUIBar::CreateControls() {
  wxString iconDir = g_Platform->GetSharedDataDir() + "uidata/MUI_flat/";

  m_padding = wxMax(ui_theme::kSpaceXs,
                    static_cast<int>(6 * m_scaleFactor + 0.5));
  m_buttonGap = wxMax(2, static_cast<int>(2 * m_scaleFactor + 0.5));
  m_groupGap = wxMax(4, static_cast<int>(6 * m_scaleFactor + 0.5));
  m_margin = wxMax(ui_theme::kSpaceSm,
                   static_cast<int>(ui_theme::kSpaceMd * m_scaleFactor + 0.5));

  if (g_bShowMuiZoomButtons) {
    m_zinButton = new MUIButton(m_parentCanvas, ID_ZOOMIN, m_scaleFactor,
                                iconDir + "MUI_zoom-in.svg");
    m_zoutButton = new MUIButton(m_parentCanvas, ID_ZOOMOUT, m_scaleFactor,
                                 iconDir + "MUI_zoom-out.svg");
  }

#ifndef __ANDROID__
  if (m_orientation == wxHORIZONTAL) {
    m_scaleButton = new MUITextButton(m_parentCanvas, wxID_ANY, m_scaleFactor,
                                      GetBackgroundColor(), "1:400000");
  }
  m_followButton = new MUIButton(
      m_parentCanvas, ID_FOLLOW, m_scaleFactor, iconDir + "MUI_follow.svg",
      iconDir + "MUI_follow_active.svg", iconDir + "MUI_follow_ahead.svg");
#endif

  m_menuButton = new MUIButton(m_parentCanvas, ID_MUI_MENU, m_scaleFactor,
                               iconDir + "MUI_menu.svg");

  LayoutControls();
}

int MUIBar::LayoutHorizontal(bool compact, int xoff, int yoff, int gap,
                             int groupGap) {
  int x = xoff;
  bool haveGroup = false;
  auto startGroup = [&]() {
    if (haveGroup) x += groupGap;
    haveGroup = true;
  };

  if (g_bShowMuiZoomButtons && m_zinButton && m_zoutButton) {
    startGroup();
    m_zinButton->m_position = wxPoint(x, yoff);
    x += m_zinButton->m_size.x + gap;
    m_zoutButton->m_position = wxPoint(x, yoff);
    x += m_zoutButton->m_size.x;
  }

  if (!compact && m_scaleButton) {
    startGroup();
    m_scaleButton->m_position = wxPoint(x, yoff);
    x += m_scaleButton->m_size.x;
  }

  if (m_followButton || m_menuButton) {
    startGroup();
    if (m_followButton) {
      m_followButton->m_position = wxPoint(x, yoff);
      x += m_followButton->m_size.x + gap;
    }
    if (m_menuButton) {
      m_menuButton->m_position = wxPoint(x, yoff);
      x += m_menuButton->m_size.x;
    }
  }
  return x;
}

int MUIBar::LayoutVertical(int xoff, int yoff, int gap) {
  int y = yoff;
  bool haveGroup = false;
  auto startGroup = [&]() {
    if (haveGroup) y += m_groupGap;
    haveGroup = true;
  };

  if (g_bShowMuiZoomButtons && m_zinButton && m_zoutButton) {
    startGroup();
    m_zinButton->m_position = wxPoint(xoff, y);
    y += m_zinButton->m_size.y + gap;
    m_zoutButton->m_position = wxPoint(xoff, y);
    y += m_zoutButton->m_size.y;
  }
  if (m_followButton || m_menuButton) {
    startGroup();
    if (m_followButton) {
      m_followButton->m_position = wxPoint(xoff, y);
      y += m_followButton->m_size.y + gap;
    }
    if (m_menuButton) {
      m_menuButton->m_position = wxPoint(xoff, y);
      y += m_menuButton->m_size.y;
    }
  }
  return y;
}

void MUIBar::LayoutControls() {
  int maxW = 0, maxH = 0;
  auto consider = [&](MUIButton* b) {
    if (!b) return;
    maxW = wxMax(maxW, b->m_size.x);
    maxH = wxMax(maxH, b->m_size.y);
  };
  if (g_bShowMuiZoomButtons) {
    consider(m_zinButton);
    consider(m_zoutButton);
  }
  consider(m_followButton);
  consider(m_menuButton);
  if (m_scaleButton) {
    maxW = wxMax(maxW, m_scaleButton->m_size.x);
    maxH = wxMax(maxH, m_scaleButton->m_size.y);
  }
  if (maxW == 0) maxW = wxMax(24, static_cast<int>(32 * m_scaleFactor));

  if (m_orientation == wxHORIZONTAL) {
    int end = LayoutHorizontal(m_compact, m_padding, m_padding, m_buttonGap,
                               m_groupGap);
    m_size = wxSize(end + m_padding, maxH + 2 * m_padding);
  } else {
    int end = LayoutVertical(m_padding, m_padding, m_buttonGap);
    m_size = wxSize(maxW + 2 * m_padding, end + m_padding);
  }
  m_panelRadius = wxMin(m_size.x, m_size.y) / 2;
}

void MUIBar::SetCompact(bool compact) {
  if (m_compact == compact) return;
  m_compact = compact;
  LayoutControls();
  InvalidateBitmap();
}

int MUIBar::GetPreferredWidth(bool compact) const {
  int w = 0;
  bool haveGroup = false;
  auto addGroup = [&]() {
    if (haveGroup) w += m_groupGap;
    haveGroup = true;
  };
  if (g_bShowMuiZoomButtons && m_zinButton && m_zoutButton) {
    addGroup();
    w += m_zinButton->m_size.x + m_buttonGap + m_zoutButton->m_size.x;
  }
  if (!compact && m_scaleButton) {
    addGroup();
    w += m_scaleButton->m_size.x;
  }
  if (m_followButton || m_menuButton) {
    addGroup();
    if (m_followButton) w += m_followButton->m_size.x;
    if (m_followButton && m_menuButton) w += m_buttonGap;
    if (m_menuButton) w += m_menuButton->m_size.x;
  }
  return w + 2 * m_padding;
}

int MUIBar::GetMargin() const { return m_margin; }

void MUIBar::SetBestPosition() {
  int x = m_parentCanvas->GetClientSize().x - m_size.x - m_margin;
  int bottomOffset = wxMax(ui_theme::kSpaceSm,
                           static_cast<int>(ui_theme::kSpaceSm * m_scaleFactor +
                                            0.5));
  int y = m_parentCanvas->GetClientSize().y - m_size.y - bottomOffset;
  x = wxMax(m_margin, x);
  y = wxMax(m_margin, y);

  m_screenPos = wxPoint(x, y);

  if (m_canvasOptions) {
    m_canvasOptions->Destroy();
    m_canvasOptions = 0;
    m_canvasOptionsBottomSheet = false;
  }
}

void MUIBar::UpdateDynamicValues() {
  if (!m_scaleButton) return;

  wxString scaleString;
  int scale = m_parentCanvas->GetScaleValue();

  if (scale != m_scale) InvalidateBitmap();
  m_scale = scale;

  if (scale < 1e6)
    scaleString.Printf("1:%d", scale);
  else
    scaleString.Printf("1:%4.1f M", scale / 1e6);

  if (m_scaleButton) m_scaleButton->SetText(scaleString);
}

void MUIBar::SetFollowButtonState(int state) {
  if (m_followButton && m_followButton->GetState() != state) {
    m_followButton->SetState(state);
    InvalidateBitmap();
  }
}

void MUIBar::HandleMenuClick() {
  if (!m_canvasOptions) {
    m_canvasOptions = new CanvasOptions(m_parentCanvas);

    //  Modern responsive drawer: a right-side sheet on wide/mouse canvases,
    //  and a bottom sheet on narrow or touch layouts.
    const wxSize canvasSize = m_parentCanvas->GetClientSize();
    const wxSize bestSize = m_canvasOptions->GetBestSize();
    const int margin = m_margin;
    m_canvasOptionsBottomSheet = g_btouch || canvasSize.x < 620;
    if (m_canvasOptionsBottomSheet) {
      int w = wxMax(240, canvasSize.x - margin * 2);
      int desiredH = wxMax(360, canvasSize.y * 3 / 5);
      int h = wxMin(desiredH, wxMax(200, canvasSize.y - margin * 2));
      w = wxMin(w, wxMax(240, canvasSize.x - margin * 2));
      m_canvasOptionsFullSize = wxSize(w, h);
      m_targetCOPos = m_parentCanvas->ClientToScreen(
          wxPoint((canvasSize.x - w) / 2, canvasSize.y - h - margin));
    } else {
      int desiredW = wxMax(bestSize.x + 12,
                           wxMin(360, static_cast<int>(canvasSize.x * 0.36)));
      int w = wxMin(desiredW, wxMax(280, canvasSize.x - margin * 2));
      int top = wxMin(m_COTopOffset, wxMax(margin, canvasSize.y / 5));
      int bottomLimit = m_screenPos.y - margin;
      int availH = wxMax(220, bottomLimit - top);
      int desiredH = wxMax(480, wxMin(600, canvasSize.y * 3 / 4));
      int h = wxMin(wxMax(bestSize.y, desiredH), availH);
      m_canvasOptionsFullSize = wxSize(w, h);
      m_targetCOPos = m_parentCanvas->ClientToScreen(
          wxPoint(canvasSize.x - w - margin, top));
    }
    m_canvasOptions->SetSize(
        wxRect(m_targetCOPos, m_canvasOptionsFullSize));
    m_currentCOPos = m_targetCOPos;
    m_canvasOptions->Move(m_currentCOPos);
    m_canvasOptions->Hide();
  }

  m_canvasOptions->SetENCAvailable(m_CanvasENCAvail);

  if (m_canvasOptions->IsShown())
    PushCanvasOptions();  // hide it
  else {
    // Grab the backing bitmap, if available

    if (m_coAnimateByBitmaps && m_capture_size_y) {
      int overShoot_x = m_canvasOptions->GetSize().x * 2 / 10;  // 20%
      m_backingPoint =
          wxPoint(m_capturePoint.x - overShoot_x, m_capturePoint.y);

      m_backingBitmap = wxBitmap(m_canvasOptionsFullSize.x + overShoot_x,
                                 m_capture_size_y, -1);
      wxMemoryDC mdcb;
      mdcb.SelectObject(m_backingBitmap);
      wxScreenDC sdc;
      mdcb.Blit(0, 0, m_canvasOptionsFullSize.x + overShoot_x, m_capture_size_y,
                &sdc, m_capturePoint.x - overShoot_x, m_capturePoint.y, wxCOPY);
      mdcb.SelectObject(wxNullBitmap);
    }
    PullCanvasOptions();
  }
}

void MUIBar::CaptureCanvasOptionsBitmap() {
  m_coSequence = 0;
  CanvasOptionTimer.Start(100, wxTIMER_ONE_SHOT);
}

void MUIBar::CaptureCanvasOptionsBitmapChain(wxTimerEvent& event) {
  if (m_coSequence == 0) {
    if (!m_canvasOptions) m_canvasOptions = new CanvasOptions(m_parentCanvas);

    wxPoint parentClientUpperRight =
        m_parentCanvas->ClientToScreen(wxPoint(m_parentCanvas->GetSize().x, 0));
    wxRect rmui = m_parentCanvas->GetMUIBarRect();
    int size_y = rmui.y - (parentClientUpperRight.y + m_COTopOffset);
    size_y -= m_parentCanvas->GetCharHeight();
    size_y = wxMax(size_y, 100);  // ensure always big enough to see
    m_capture_size_y = size_y;

    m_canvasOptions->SetSize(wxSize(-1, size_y));

    m_capturePoint = m_parentCanvas->ClientToScreen(
        wxPoint(m_parentCanvas->GetSize().x, m_COTopOffset));
    m_canvasOptions->Move(m_capturePoint);
    m_canvasOptions->Show();

    m_coSequence++;
    CanvasOptionTimer.Start(1, wxTIMER_ONE_SHOT);
  }

  else if (m_coSequence == 1) {
    m_capturePoint = m_parentCanvas->ClientToScreen(
        wxPoint(m_parentCanvas->GetSize().x - m_canvasOptionsFullSize.x,
                m_COTopOffset));
    m_canvasOptions->Move(m_capturePoint);

    m_coSequence++;
    CanvasOptionTimer.Start(1, wxTIMER_ONE_SHOT);
  }

  else if (m_coSequence == 2) {
    m_animateBitmap =
        wxBitmap(m_canvasOptions->GetSize().x, m_capture_size_y, -1);
    wxMemoryDC mdc(m_animateBitmap);

    wxScreenDC sdc;

    mdc.Blit(0, 0, m_canvasOptions->GetSize().x, m_capture_size_y, &sdc,
             m_capturePoint.x, m_capturePoint.y, wxCOPY);
    mdc.SelectObject(wxNullBitmap);

    // delete m_canvasOptions;
    // m_canvasOptions = NULL;
  }
}

wxBitmap& MUIBar::CreateBitmap(double displayScale) {
  if (displayScale < 0.5) displayScale = 1.0;
  if (m_bitmap.IsOk() && fabs(m_bitmapScale - displayScale) < 0.01)
    return m_bitmap;

  const ui_theme::HudPalette pal = ui_theme::GetHudPalette(m_cs);
  const int width = wxMax(1, static_cast<int>(m_size.x * displayScale + 0.5));
  const int height = wxMax(1, static_cast<int>(m_size.y * displayScale + 0.5));

  wxMemoryDC mdc;
  wxBitmap bm(width, height, 32);
  mdc.SelectObject(bm);
  mdc.SetBackground(wxBrush(GetBackgroundColor()));
  mdc.Clear();

  //  Draw the rounded HUD panel, hairline border and interaction highlight.
#if wxUSE_GRAPHICS_CONTEXT
  {
    std::unique_ptr<wxGraphicsContext> gc(
        wxGraphicsContext::Create(mdc));
    if (gc) {
      const double radius = m_panelRadius * displayScale;
      gc->SetBrush(gc->CreateBrush(wxBrush(GetBackgroundColor())));
      wxPen borderPen(pal.border, wxMax(1, static_cast<int>(displayScale + 0.5)));
      gc->SetPen(gc->CreatePen(borderPen));
      gc->DrawRoundedRectangle(0.5, 0.5, width - 1.0, height - 1.0, radius);

      auto drawHighlight = [&](int control) {
        if (control == MUI_CTL_NONE) return;
        wxPoint pos;
        wxSize sz;
        switch (control) {
          case MUI_CTL_ZOOM_IN:
            if (!m_zinButton) return;
            pos = m_zinButton->m_position;
            sz = m_zinButton->m_size;
            break;
          case MUI_CTL_ZOOM_OUT:
            if (!m_zoutButton) return;
            pos = m_zoutButton->m_position;
            sz = m_zoutButton->m_size;
            break;
          case MUI_CTL_SCALE:
            if (!m_scaleButton || m_compact) return;
            pos = m_scaleButton->m_position;
            sz = m_scaleButton->m_size;
            break;
          case MUI_CTL_FOLLOW:
            if (!m_followButton) return;
            pos = m_followButton->m_position;
            sz = m_followButton->m_size;
            break;
          case MUI_CTL_MENU:
            if (!m_menuButton) return;
            pos = m_menuButton->m_position;
            sz = m_menuButton->m_size;
            break;
          default:
            return;
        }
        const wxColour& col =
            (m_pressedControl == control) ? pal.pressed : pal.hover;
        const double inset = 2.0 * displayScale;
        const double x = pos.x * displayScale + inset;
        const double y = pos.y * displayScale + inset;
        const double w = sz.x * displayScale - 2 * inset;
        const double h = sz.y * displayScale - 2 * inset;
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->SetBrush(gc->CreateBrush(wxBrush(col)));
        gc->DrawRoundedRectangle(x, y, w, h,
                                 wxMax(4.0, wxMin(w, h) * 0.42));
      };

      if (m_pressedControl != MUI_CTL_NONE)
        drawHighlight(m_pressedControl);
      else
        drawHighlight(m_hoverControl);

      //  Subtle accent marker when follow mode is active.
      if (m_followButton && m_followButton->GetState() != 0) {
        const wxPoint pos = m_followButton->m_position;
        const wxSize sz = m_followButton->m_size;
        const double w = wxMax(6.0, 10.0 * displayScale);
        const double h = wxMax(2.0, 2.0 * displayScale);
        const double x =
            (pos.x + sz.x / 2.0) * displayScale - w / 2.0;
        const double y = (pos.y + sz.y) * displayScale - h -
                         4.0 * displayScale;
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->SetBrush(gc->CreateBrush(wxBrush(pal.accent)));
        gc->DrawRoundedRectangle(x, y, w, h, h / 2.0);
      }
      gc->Flush();
    }
  }
#endif

  auto drawButton = [&](MUIButton* button) {
    if (!button) return;
    button->SetRasterScale(displayScale);
    wxBitmap bmp = button->GetButtonBitmap();
    if (!bmp.IsOk()) return;
    const int x = static_cast<int>(button->m_position.x * displayScale + 0.5);
    const int y = static_cast<int>(button->m_position.y * displayScale + 0.5);
    mdc.DrawBitmap(bmp, x, y, false);
  };

  if (g_bShowMuiZoomButtons) {
    drawButton(m_zinButton);
    drawButton(m_zoutButton);
  }
  drawButton(m_followButton);
  drawButton(m_menuButton);

  if (!m_compact && m_scaleButton) {
    m_scaleButton->SetRasterScale(displayScale);
    wxBitmap bmp = m_scaleButton->GetButtonBitmap();
    if (bmp.IsOk()) {
      const int bx = static_cast<int>(
          (m_scaleButton->m_position.x +
           (m_scaleButton->m_size.x - bmp.GetWidth() / displayScale) / 2.0) *
              displayScale +
          0.5);
      const int by = static_cast<int>(
          (m_scaleButton->m_position.y +
           (m_scaleButton->m_size.y - bmp.GetHeight() / displayScale) / 2.0) *
              displayScale +
          0.5);
      mdc.DrawBitmap(bmp, bx, by, false);
    }
  }

  mdc.SelectObject(wxNullBitmap);

  m_bitmap = bm;
  m_bitmapScale = displayScale;
  m_textureDirty = true;
  return m_bitmap;
}

void MUIBar::DrawGL(ocpnDC& gldc, double displayScale) {
#ifdef ocpnUSE_GL
  if (displayScale < 0.5) displayScale = 1.0;
  CreateBitmap(displayScale);
  if (!m_bitmap.IsOk()) return;

  const int width = m_bitmap.GetWidth();
  const int height = m_bitmap.GetHeight();

  // Make a GL texture once and only re-upload when the cached bitmap changes.
  if (!m_texture) {
    glGenTextures(1, &m_texture);
    glBindTexture(g_texture_rectangle_format, m_texture);
    glTexParameterf(g_texture_rectangle_format, GL_TEXTURE_MIN_FILTER,
                    GL_LINEAR);
    glTexParameteri(g_texture_rectangle_format, GL_TEXTURE_MAG_FILTER,
                    GL_LINEAR);
    glTexParameteri(g_texture_rectangle_format, GL_TEXTURE_WRAP_S,
                    GL_CLAMP_TO_EDGE);
    glTexParameteri(g_texture_rectangle_format, GL_TEXTURE_WRAP_T,
                    GL_CLAMP_TO_EDGE);
    m_textureDirty = true;
  } else {
    glBindTexture(g_texture_rectangle_format, m_texture);
  }

  if (m_textureDirty) {
    wxImage image = m_bitmap.ConvertToImage();
    unsigned char* d = image.GetData();
    if (d) {
      const ui_theme::HudPalette pal = ui_theme::GetHudPalette(m_cs);
      unsigned char* e = new unsigned char[4 * width * height];
      const double radius =
          wxMin(m_panelRadius * displayScale, wxMin(width, height) * 0.5);
      for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
          const int i = y * width + x;
          memcpy(e + 4 * i, d + 3 * i, 3);
          const double sx = x + 0.5;
          const double sy = y + 0.5;
          const double qx = wxMax(radius, wxMin(width - radius, sx));
          const double qy = wxMax(radius, wxMin(height - radius, sy));
          const double dist = hypot(sx - qx, sy - qy);
          double coverage = 1.0;
          if (dist > radius)
            coverage = wxMax(0.0, (radius + 0.75 - dist) / 0.75);
          e[4 * i + 3] = static_cast<unsigned char>(
              wxMin(255.0, coverage * pal.opacity + 0.5));
        }
      }
      glTexImage2D(g_texture_rectangle_format, 0, GL_RGBA, width, height, 0,
                   GL_RGBA, GL_UNSIGNED_BYTE, e);
      delete[] e;
      m_textureDirty = false;
    }
  }

  glEnable(g_texture_rectangle_format);
  glBindTexture(g_texture_rectangle_format, m_texture);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  const float x0 =
      static_cast<float>(m_screenPos.x * displayScale);
  const float y0 =
      static_cast<float>(m_screenPos.y * displayScale);
  const float x1 =
      static_cast<float>((m_screenPos.x + m_size.x) * displayScale);
  const float y1 =
      static_cast<float>((m_screenPos.y + m_size.y) * displayScale);

  const float tx =
      (GL_TEXTURE_RECTANGLE_ARB == g_texture_rectangle_format)
          ? static_cast<float>(width)
          : 1.0f;
  const float ty =
      (GL_TEXTURE_RECTANGLE_ARB == g_texture_rectangle_format)
          ? static_cast<float>(height)
          : 1.0f;

  float coords[8] = {x0, y0, x1, y0, x1, y1, x0, y1};
  float uv[8] = {0, 0, tx, 0, tx, ty, 0, ty};

  m_parentCanvas->GetglCanvas()->RenderTextures(gldc, coords, uv, 4,
                                                m_parentCanvas->GetpVP());

  glDisable(g_texture_rectangle_format);
  glBindTexture(g_texture_rectangle_format, 0);
  glDisable(GL_BLEND);
#endif

  return;
}

void MUIBar::DrawDC(ocpnDC& dc, double displayScale) {
  CreateBitmap(1.0);
  dc.DrawBitmap(m_bitmap, m_screenPos.x, m_screenPos.y, false);
}

void MUIBar::ResetCanvasOptions() {
  delete m_canvasOptions;
  m_canvasOptions = NULL;
}

void MUIBar::PullCanvasOptions() {
  if (!m_canvasOptions) return;
  if (!m_bEffects) {
    m_canvasOptions->SetSize(
        wxRect(m_targetCOPos, m_canvasOptionsFullSize));
    m_canvasOptions->Move(m_targetCOPos);
    m_canvasOptions->Show();
    m_canvasOptions->Raise();
    wxWindow* co = m_canvasOptions;
    co->CallAfter([co]() {
      if (co->IsShown()) co->Raise();
    });
    return;
  }

  //  Capture the animation bitmap, if required..

  if (m_coAnimateByBitmaps && !m_animateBitmap.IsOk()) {
    m_canvasOptions->Move(m_targetCOPos);
    m_canvasOptions->Show();
    CaptureCanvasOptionsBitmap();
    return;
  }

  //  Setup animation parameters
  //  Start Position
  m_startCOPos = m_canvasOptions->GetPosition();

  //  Present Position
  m_currentCOPos = m_startCOPos;

  m_animationType = CO_ANIMATION_CUBIC_REVERSE;  // CO_ANIMATION_CUBIC_BACK_IN;
  m_animateSteps = 10;
  m_animationTotalTime = 200;  // msec

  m_pushPull = CO_PULL;
  auto pcc = dynamic_cast<ChartCanvas*>(m_parentCanvas);
  pcc->m_b_paint_enable = false;

  // Start the animation....
  m_animateStep = 0;
  m_canvasOptionsAnimationTimer.Start(10, true);
  m_canvasOptions->Move(m_targetCOPos);
  m_canvasOptions->Hide();
}

void MUIBar::PushCanvasOptions() {
  if (!m_bEffects) {
    m_canvasOptions->Hide();
    return;
  }

  //  Setup animation parameters

  //  Targeted off-screen position for the slide-out animation.
  const wxSize canvasSize = m_parentCanvas->GetClientSize();
  wxPoint offscreen =
      m_canvasOptionsBottomSheet
          ? wxPoint(m_targetCOPos.x, canvasSize.y + m_margin)
          : wxPoint(canvasSize.x + m_margin, m_targetCOPos.y);
  m_targetCOPos = m_parentCanvas->ClientToScreen(offscreen);

  //  Start Position
  m_startCOPos = m_canvasOptions->GetPosition();

  //  Present Position
  m_currentCOPos = m_startCOPos;

  //  Animation type
  m_animationType = CO_ANIMATION_LINEAR;
  m_animateSteps = 5;
  m_animationTotalTime = 100;  // msec
  m_pushPull = CO_PUSH;
  auto pcc = dynamic_cast<ChartCanvas*>(m_parentCanvas);

  // Start the animation....
  m_animateStep = 0;
  m_canvasOptionsAnimationTimer.Start(10, true);
  m_canvasOptions->Show();
}

void MUIBar::onCanvasOptionsAnimationTimerEvent(wxTimerEvent& event) {
  double progress = m_animateStep / (double)m_animateSteps;
  double valueX = getValue(m_animationType, progress);

  double dx = (m_targetCOPos.x - m_startCOPos.x) * valueX;

  wxPoint newPos = wxPoint(m_startCOPos.x + dx, m_currentCOPos.y);

  int size_x;
  if (m_pushPull == CO_PULL)
    size_x = abs(dx);
  else
    size_x = (m_targetCOPos.x - m_startCOPos.x) - abs(dx);

  if (!m_coAnimateByBitmaps) {
    m_canvasOptions->SetSize(newPos.x, newPos.y, size_x, wxDefaultCoord,
                             wxSIZE_USE_EXISTING);
    // m_canvasOptions->GetSizer()->Layout();
    m_canvasOptions->Show();
  } else {
    m_canvasOptions->Hide();
    wxScreenDC sdc;

    if (1 /*m_pushPull == CO_PULL*/) {
      //  restore Backing bitmap, to cover any overshoot
      if (m_backingBitmap.IsOk()) {
        wxMemoryDC mdc_back(m_backingBitmap);
        sdc.Blit(m_backingPoint.x, m_backingPoint.y,
                 m_backingBitmap.GetWidth() - size_x,
                 m_backingBitmap.GetHeight(), &mdc_back, 0, 0, wxCOPY);
      }
    }

    wxMemoryDC mdc(m_animateBitmap);
    sdc.Blit(newPos.x, newPos.y, size_x, m_animateBitmap.GetHeight(), &mdc, 0,
             0, wxCOPY);
    mdc.SelectObject(wxNullBitmap);
  }

  m_currentCOPos = newPos;

  double dt = m_animationTotalTime / m_animateSteps;

  if (m_animateStep++ < m_animateSteps + 1) {
    m_canvasOptionsAnimationTimer.Start(dt, true);
  } else {
    m_currentCOPos = m_targetCOPos;
    m_canvasOptions->Show(m_pushPull == CO_PULL);

    auto pcc = dynamic_cast<ChartCanvas*>(m_parentCanvas);
    if (pcc) {
      pcc->m_b_paint_enable = true;

      if (m_pushPull == CO_PUSH) {
        delete m_canvasOptions;
        m_canvasOptions = NULL;
      }
#ifdef __WXOSX__
      if (m_pushPull == CO_PUSH) pcc->TriggerDeferredFocus();
#else
      pcc->TriggerDeferredFocus();
#endif

      pcc->Refresh();
    }
  }
}

//   Animation support

double bounceMaker(double t, double c, double a) {
  if (t == 1.0) return c;
  if (t < (4 / 11.0)) {
    return c * (7.5625 * t * t);
  } else if (t < (8 / 11.0)) {
    t -= (6 / 11.0);
    return -a * (1. - (7.5625 * t * t + .75)) + c;
  } else if (t < (10 / 11.0)) {
    t -= (9 / 11.0);
    return -a * (1. - (7.5625 * t * t + .9375)) + c;
  } else {
    t -= (21 / 22.0);
    return -a * (1. - (7.5625 * t * t + .984375)) + c;
  }
}

double getValue(int animationType, double t) {
  double value = 0;
  double s = 1;
  double tp;
  switch (animationType) {
    case CO_ANIMATION_LINEAR:
    default:
      value = t;
      break;
    case CO_ANIMATION_CUBIC:
      tp = t - 1.0;
      value = tp * tp * tp + 1;
      // value = t*t*t;
      break;
    case CO_ANIMATION_CUBIC_REVERSE:
      tp = t - 1.0;
      value = tp * tp * tp + 1;
      break;
    case CO_ANIMATION_CUBIC_BOUNCE_IN:
      value = bounceMaker(t, 1, s);
      break;

    case CO_ANIMATION_CUBIC_BACK_IN:
      tp = t - 1.0;
      value = tp * tp * ((s + 1) * tp + s) + 1;
      break;
  }

  return value;
}
