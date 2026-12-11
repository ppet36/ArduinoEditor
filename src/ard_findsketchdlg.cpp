/*
 * Arduino Editor
 * Copyright (c) 2025 Pavel Petržela
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "ard_findsketchdlg.hpp"

#include <cwctype>
#include <regex>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/listctrl.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

FindSketchDialog::FindSketchDialog(wxWindow *parent)
    : wxDialog(parent, wxID_ANY, _("Find in sketch"), wxDefaultPosition, wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
  auto *layout = new wxBoxSizer(wxVERTICAL);
  auto *queryRow = new wxBoxSizer(wxHORIZONTAL);
  m_query = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
  m_search = new wxButton(this, wxID_ANY, _("Search"));
  queryRow->Add(new wxStaticText(this, wxID_ANY, _("Search:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  queryRow->Add(m_query, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  queryRow->Add(m_search, 0, wxALIGN_CENTER_VERTICAL);
  layout->Add(queryRow, 0, wxEXPAND | wxALL, 8);

  auto *options = new wxBoxSizer(wxHORIZONTAL);
  m_matchCase = new wxCheckBox(this, wxID_ANY, _("Match case"));
  m_wholeWord = new wxCheckBox(this, wxID_ANY, _("Whole words only"));
  m_regex = new wxCheckBox(this, wxID_ANY, _("Regular expression"));
  for (auto *option : {m_matchCase, m_wholeWord, m_regex}) {
    options->Add(option, 0, wxRIGHT, 12);
    option->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &) { ClearResults(); });
  }
  layout->Add(options, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);

  m_results = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, wxSize(720, 300),
                             wxLC_REPORT | wxLC_SINGLE_SEL);
  m_results->InsertColumn(0, _("File"), wxLIST_FORMAT_LEFT, 230);
  m_results->InsertColumn(1, _("Line"), wxLIST_FORMAT_RIGHT, 65);
  m_results->InsertColumn(2, _("Column"), wxLIST_FORMAT_RIGHT, 75);
  m_results->InsertColumn(3, _("Text"), wxLIST_FORMAT_LEFT, 345);
  layout->Add(m_results, 1, wxEXPAND | wxLEFT | wxRIGHT, 8);

  auto *footer = new wxBoxSizer(wxHORIZONTAL);
  m_status = new wxStaticText(this, wxID_ANY, wxEmptyString);
  m_open = new wxButton(this, wxID_ANY, _("Open match"));
  footer->Add(m_status, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  footer->Add(m_open, 0, wxRIGHT, 8);
  footer->Add(new wxButton(this, wxID_CANCEL, _("Close")));
  layout->Add(footer, 0, wxEXPAND | wxALL, 8);
  SetSizerAndFit(layout);
  SetMinSize(wxSize(560, 340));
  CentreOnParent();

  m_query->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { ClearResults(); });
  m_query->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent &) { Search(); });
  m_query->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &event) {
    if (event.GetKeyCode() == WXK_DOWN && !m_matches.empty()) {
      m_results->SetFocus();
    } else {
      event.Skip();
    }
  });
  m_search->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { Search(); });
  m_open->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
    OpenResult(m_results->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED));
  });
  m_results->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent &) { m_open->Enable(); });
  m_results->Bind(wxEVT_LIST_ITEM_DESELECTED, [this](wxListEvent &) { m_open->Disable(); });
  m_results->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent &event) { OpenResult(event.GetIndex()); });

  ClearResults();
}

int FindSketchDialog::SearchSketch(const std::string &root, const std::vector<SketchFileBuffer> &files) {
  m_root = root;
  m_files = &files;
  Search();
  m_query->SetFocus();
  m_query->SelectAll();
  const int result = ShowModal();
  m_files = nullptr;
  return result;
}

void FindSketchDialog::ClearResults() {
  m_results->DeleteAllItems();
  m_matches.clear();
  m_status->SetLabel(wxEmptyString);
  m_search->Enable(!m_query->IsEmpty());
  m_open->Disable();
}

void FindSketchDialog::OpenResult(long index) {
  if (index >= 0 && static_cast<size_t>(index) < m_matches.size()) {
    m_match = m_matches[index];
    EndModal(wxID_OK);
  }
}

void FindSketchDialog::Search() {
  ClearResults();
  if (!m_files || m_query->IsEmpty()) {
    return;
  }

  const size_t maxResults = 2000;
  const bool matchCase = m_matchCase->GetValue();
  const bool wholeWord = m_wholeWord->GetValue();
  const bool useRegex = m_regex->GetValue();
  const wxString query = m_query->GetValue();
  const std::wstring needle = (matchCase ? query : query.Lower()).ToStdWstring();
  std::wregex expression;
  if (useRegex) {
    try {
      std::wstring pattern = query.ToStdWstring();
      if (wholeWord) {
        pattern = L"\b(?:" + pattern + L")\b";
      }
      expression.assign(pattern, matchCase ? std::regex::ECMAScript : std::regex::ECMAScript | std::regex::icase);
    } catch (const std::regex_error &) {
      m_status->SetLabel(_("Invalid regular expression."));
      return;
    }
  }

  const auto isWordChar = [](wchar_t ch) { return ch == L'_' || std::iswalnum(ch); };
  bool truncated = false;
  m_results->Freeze();
  try {
    for (const auto &file : *m_files) {
      const auto path = wxString::FromUTF8(StripFilename(m_root, file.filename));
      const auto &code = file.code;
      size_t start = code.compare(0, 3, "\xef\xbb\xbf") == 0 ? 3 : 0;
      for (int lineNumber = 1; start <= code.size() && !truncated; ++lineNumber) {
        const size_t end = code.find_first_of("\r\n", start);
        const size_t size = (end == std::string::npos ? code.size() : end) - start;
        const wxString text = wxString::FromUTF8(code.data() + start, size);
        start = end == std::string::npos ? code.size() + 1 : end + 1;
        if (end != std::string::npos && code[end] == '\r' && start < code.size() && code[start] == '\n') {
          ++start;
        }
        if (size != 0 && text.empty()) {
          continue;
        }
        const std::wstring line = text.ToStdWstring();

        const auto addMatch = [&](size_t offset, size_t length) {
          if (m_matches.size() == maxResults) {
            truncated = true;
            return;
          }
          const wxString prefix(line.substr(0, offset));
          const int column = static_cast<int>(wxToStd(prefix).size()) + 1;
          const int bytes = static_cast<int>(wxToStd(wxString(line.substr(offset, length))).size());
          const long row = m_results->InsertItem(m_matches.size(), path);
          m_results->SetItem(row, 1, wxString::Format(wxT("%d"), lineNumber));
          m_results->SetItem(row, 2, wxString::Format(wxT("%zu"), prefix.length() + 1));
          wxString preview = text;
          m_results->SetItem(row, 3, preview.Trim(false).Left(400));
          m_matches.push_back({{file.filename, lineNumber, column}, bytes});
        };

        if (useRegex) {
          for (std::wsregex_iterator it(line.begin(), line.end(), expression), last; it != last && !truncated; ++it) {
            addMatch(it->position(), it->length());
          }
        } else {
          const std::wstring haystack = matchCase ? line : text.Lower().ToStdWstring();
          size_t offset = haystack.find(needle);
          while (offset != std::wstring::npos && !truncated) {
            const size_t after = offset + needle.size();
            if (!wholeWord || ((offset == 0 || !isWordChar(line[offset - 1])) &&
                               (after == line.size() || !isWordChar(line[after])))) {
              addMatch(offset, needle.size());
              offset = haystack.find(needle, after);
            } else {
              offset = haystack.find(needle, offset + 1);
            }
          }
        }
      }
      if (truncated) {
        break;
      }
    }
  } catch (const std::regex_error &) {
    ClearResults();
    m_results->Thaw();
    m_status->SetLabel(_("Regular expression is too complex."));
    return;
  }
  m_results->Thaw();

  if (m_matches.empty()) {
    m_status->SetLabel(_("No matches found."));
    return;
  }

  m_results->SetItemState(0, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED,
                          wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
  m_open->Enable();
  const int count = static_cast<int>(m_matches.size());
  m_status->SetLabel(truncated ? wxString::Format(_("Showing first %d matches."), count)
                               : wxString::Format(_("Matches: %d"), count));
}
