/*
 * This project is licensed under the MIT license. For more information see the
 * LICENSE file.
 */
#pragma once

// -----------------------------------------------------------------------------

#include <algorithm>
#include <functional>
#include <regex>
#include <string>
#include <vector>

#include "maddy/blockparser.h"

// -----------------------------------------------------------------------------

namespace maddy {

// -----------------------------------------------------------------------------

/**
 * TableParser
 *
 * For more information, see the docs folder.
 *
 * @class
 */
class TableParser : public BlockParser {
public:
  /**
   * ctor
   *
   * @method
   * @param {std::function<void(std::string&)>} parseLineCallback
   * @param {std::function<std::shared_ptr<BlockParser>(const std::string&
   * line)>} getBlockParserForLineCallback
   */
  TableParser(
      std::function<void(std::string &)> parseLineCallback,
      std::function<std::shared_ptr<BlockParser>(const std::string &line)>
          getBlockParserForLineCallback)
      : BlockParser(parseLineCallback, getBlockParserForLineCallback), isStarted(false), isFinished(false), currentBlock(0), currentRow(0) {}

  /**
   * IsStartingLine
   *
   * If the line has exact `|table>`, then it is starting the table.
   *
   * @method
   * @param {const std::string&} line
   * @return {bool}
   */
  static bool IsStartingLine(const std::string &line) {
    static std::string matchString("|table>");
    return line == matchString;
  }

  /**
   * AddLine
   *
   * Adding a line which has to be parsed.
   *
   * @method
   * @param {std::string&} line
   * @return {void}
   */
  void AddLine(std::string &line) override {
    if (!this->isStarted && line == "|table>") {
      this->isStarted = true;
      return;
    }

    if (this->isStarted) {
      if (line == "- | - | -") {
        ++this->currentBlock;
        this->currentRow = 0;
        return;
      }

      if (line == "|<table") {
        static std::string emptyLine = "";
        this->parseBlock(emptyLine);
        this->isFinished = true;
        return;
      }

      if (this->table.size() < this->currentBlock + 1) {
        this->table.push_back(std::vector<std::vector<std::string>>());
      }
      this->table[this->currentBlock].push_back(std::vector<std::string>());

      std::string segment;
      std::stringstream streamToSplit(line);

      while (std::getline(streamToSplit, segment, '|')) {
        this->parseLine(segment);
        this->table[this->currentBlock][this->currentRow].push_back(segment);
      }

      ++this->currentRow;
    }
  }

  /**
   * IsFinished
   *
   * A table ends with `|<table`.
   *
   * @method
   * @return {bool}
   */
  bool IsFinished() const override { return this->isFinished; }

protected:
  bool isInlineBlockAllowed() const override { return false; }

  bool isLineParserAllowed() const override { return true; }

  void parseBlock(std::string &) override {
    result << "<table>";

    bool hasHeader = false;
    bool hasFooter = false;
    bool isFirstBlock = true;
    uint32_t currentBlockNumber = 0;

    if (this->table.size() > 1) {
      hasHeader = true;
    }

    if (this->table.size() >= 3) {
      hasFooter = true;
    }

    for (const std::vector<std::vector<std::string>> &block : this->table) {
      bool isInHeader = false;
      bool isInFooter = false;
      ++currentBlockNumber;

      if (hasHeader && isFirstBlock) {
        result << "<thead>";
        isInHeader = true;
      } else if (hasFooter && currentBlockNumber == this->table.size()) {
        result << "<tfoot>";
        isInFooter = true;
      } else {
        result << "<tbody>";
      }

      for (const std::vector<std::string> &row : block) {
        result << "<tr>";

        for (const std::string &column : row) {
          if (isInHeader) {
            result << "<th>";
          } else {
            result << "<td>";
          }

          result << column;

          if (isInHeader) {
            result << "</th>";
          } else {
            result << "</td>";
          }
        }

        result << "</tr>";
      }

      if (isInHeader) {
        result << "</thead>";
      } else if (isInFooter) {
        result << "</tfoot>";
      } else {
        result << "</tbody>";
      }

      isFirstBlock = false;
    }

    result << "</table>";
  }

private:
  bool isStarted;
  bool isFinished;
  uint32_t currentBlock;
  uint32_t currentRow;
  std::vector<std::vector<std::vector<std::string>>> table;
}; // class TableParser

// GitHub-style pipe tables use a delimiter row to distinguish them from prose.
class PipeTable {
public:
  using Row = std::vector<std::string>;

  static Row SplitRow(const std::string &line) {
    const auto first = line.find_first_not_of(" \t");
    if (first == std::string::npos || first > 3 || line.find('\t') < first ||
        line.find('|', first) == std::string::npos)
      return {};

    const auto last = line.find_last_not_of(" \t");
    Row cells;
    std::string cell;
    bool hasPipe = line[first] == '|';
    for (size_t i = first + hasPipe; i <= last; ++i) {
      if (line[i] == '\\' && i < last && (line[i + 1] == '|' || line[i + 1] == '\\')) {
        // Keep escaped backslashes intact for the inline parser.
        if (line[i + 1] == '\\')
          cell += '\\';
        cell += line[++i];
      } else if (line[i] == '|') {
        cells.push_back(Trim(cell));
        cell.clear();
        hasPipe = true;
        if (i == last)
          return cells;
      } else {
        cell += line[i];
      }
    }
    if (hasPipe)
      cells.push_back(Trim(cell));
    return cells;
  }

  bool Start(Row header, const Row &delimiter) {
    if (header.empty() || header.size() != delimiter.size())
      return false;

    std::vector<std::string> alignment;
    for (const auto &cell : delimiter) {
      if (cell.empty())
        return false;
      const bool left = cell.front() == ':';
      const bool right = cell.back() == ':';
      if (cell.size() <= static_cast<size_t>(left + right) ||
          !std::all_of(cell.begin() + left, cell.end() - right, [](char c) { return c == '-'; }))
        return false;
      alignment.push_back(right ? (left ? "center" : "right") : (left ? "left" : ""));
    }

    alignment_ = std::move(alignment);
    rows_.push_back(std::move(header));
    return true;
  }

  bool StartFlattened(const Row &cells) {
    // When rows are joined with spaces, each adjacent pair of outer pipes
    // becomes an empty cell. The delimiter and matching widths confirm it.
    const auto boundary = std::find(cells.begin(), cells.end(), "");
    const size_t width = static_cast<size_t>(boundary - cells.begin());
    if (width == 0 || width == cells.size() || (cells.size() + 1) % (width + 1) != 0)
      return false;

    for (size_t i = width; i < cells.size(); i += width + 1) {
      if (!cells[i].empty())
        return false;
    }

    if (!Start(Row(cells.begin(), boundary), Row(boundary + 1, boundary + 1 + width)))
      return false;

    for (auto row = boundary + 1 + width; row != cells.end();) {
      const auto first = row + 1;
      row = first + width;
      AddRow(Row(first, row));
    }
    return true;
  }

  void AddRow(Row cells) {
    cells.resize(alignment_.size());
    rows_.push_back(std::move(cells));
  }

  std::string Render(const std::function<void(std::string &)> &parseInline) {
    std::string html = "<table border=\"1\" cellspacing=\"0\" cellpadding=\"4\">";
    for (size_t row = 0; row < rows_.size(); ++row) {
      const std::string tag = row == 0 ? "th" : "td";
      html += "<tr>";
      for (size_t col = 0; col < alignment_.size(); ++col) {
        auto &cell = rows_[row][col];
        parseInline(cell);
        html += "<" + tag;
        if (!alignment_[col].empty())
          html += " align=\"" + alignment_[col] + "\"";
        html += ">" + cell + "</" + tag + ">";
      }
      html += "</tr>";
    }
    return html + "</table>\n";
  }

private:
  static std::string Trim(const std::string &text) {
    const auto first = text.find_first_not_of(" \t");
    return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(" \t") - first + 1);
  }

  std::vector<std::string> alignment_;
  std::vector<Row> rows_;
};

// -----------------------------------------------------------------------------

} // namespace maddy
