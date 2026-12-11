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

#pragma once

#include "ard_cc.hpp"
#include "utils.hpp"

#include <wx/dialog.h>

class wxButton;
class wxCheckBox;
class wxListCtrl;
class wxStaticText;
class wxTextCtrl;

class FindSketchDialog : public wxDialog {
public:
  struct Match {
    JumpTarget target;
    int length; // UTF-8 bytes
  };

  explicit FindSketchDialog(wxWindow *parent);
  int SearchSketch(const std::string &root, const std::vector<SketchFileBuffer> &files);
  const Match &GetMatch() const { return m_match; }

private:
  void Search();
  void ClearResults();
  void OpenResult(long index);

  wxTextCtrl *m_query;
  wxCheckBox *m_matchCase;
  wxCheckBox *m_wholeWord;
  wxCheckBox *m_regex;
  wxListCtrl *m_results;
  wxStaticText *m_status;
  wxButton *m_search;
  wxButton *m_open;
  const std::vector<SketchFileBuffer> *m_files = nullptr;
  std::string m_root;
  std::vector<Match> m_matches;
  Match m_match{};
};
