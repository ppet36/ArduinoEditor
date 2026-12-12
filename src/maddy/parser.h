/*
 * This project is licensed under the MIT license. For more information see the
 * LICENSE file.
 */
#pragma once

// -----------------------------------------------------------------------------

#include <functional>
#include <memory>
#include <string>

#include "maddy/parserconfig.h"

// BlockParser
#include "maddy/checklistparser.h"
#include "maddy/codeblockparser.h"
#include "maddy/headlineparser.h"
#include "maddy/horizontallineparser.h"
#include "maddy/htmlparser.h"
#include "maddy/latexblockparser.h"
#include "maddy/orderedlistparser.h"
#include "maddy/paragraphparser.h"
#include "maddy/quoteparser.h"
#include "maddy/tableparser.h"
#include "maddy/unorderedlistparser.h"

// LineParser
#include "maddy/breaklineparser.h"
#include "maddy/emphasizedparser.h"
#include "maddy/imageparser.h"
#include "maddy/inlinecodeparser.h"
#include "maddy/italicparser.h"
#include "maddy/linkparser.h"
#include "maddy/strikethroughparser.h"
#include "maddy/strongparser.h"

// -----------------------------------------------------------------------------

namespace maddy {

// -----------------------------------------------------------------------------

/**
 * Parser
 *
 * Transforms Markdown to HTML
 *
 * @class
 */
class Parser {
public:
  /**
   * Version info
   *
   * Check https://github.com/progsource/maddy/blob/master/CHANGELOG.md
   * for the changelog.
   */
  static const std::string &version() {
    static const std::string v = "1.6.0"; // MADDY_VERSION_LINE_REPLACEMENT
    return v;
  }

  /**
   * ctor
   *
   * Initializes all `LineParser`
   *
   * @method
   */
  Parser(std::shared_ptr<ParserConfig> config = nullptr) : config(config) {
    if (!this->config ||
        (this->config->enabledParsers & maddy::types::BREAKLINE_PARSER) != 0) {
      this->breakLineParser = std::make_shared<BreakLineParser>();
    }

    if (!this->config ||
        (this->config->enabledParsers & maddy::types::EMPHASIZED_PARSER) != 0) {
      this->emphasizedParser = std::make_shared<EmphasizedParser>();
    }

    if (!this->config ||
        (this->config->enabledParsers & maddy::types::IMAGE_PARSER) != 0) {
      this->imageParser = std::make_shared<ImageParser>();
    }

    if (!this->config ||
        (this->config->enabledParsers & maddy::types::INLINE_CODE_PARSER) != 0) {
      this->inlineCodeParser = std::make_shared<InlineCodeParser>();
    }

    if (!this->config ||
        (this->config->enabledParsers & maddy::types::ITALIC_PARSER) != 0) {
      this->italicParser = std::make_shared<ItalicParser>();
    }

    if (!this->config ||
        (this->config->enabledParsers & maddy::types::LINK_PARSER) != 0) {
      this->linkParser = std::make_shared<LinkParser>();
    }

    if (!this->config || (this->config->enabledParsers &
                          maddy::types::STRIKETHROUGH_PARSER) != 0) {
      this->strikeThroughParser = std::make_shared<StrikeThroughParser>();
    }

    if (!this->config ||
        (this->config->enabledParsers & maddy::types::STRONG_PARSER) != 0) {
      this->strongParser = std::make_shared<StrongParser>();
    }
  }

  /**
   * Parse
   *
   * @method
   * @param {const std::istream&} markdown
   * @return {std::string} HTML
   */
  std::string Parse(std::istream &markdown, bool closeOpenCodeBlock = false) const {
    std::string result = "";
    std::shared_ptr<BlockParser> currentBlockParser = nullptr;

    std::string nextLine;
    auto readNext = [&]() {
      if (!std::getline(markdown, nextLine))
        return false;
      if (!nextLine.empty() && nextLine.back() == '\r')
        nextLine.pop_back();
      return true;
    };
    bool hasNext = readNext();
    const bool tablesEnabled = !config || (config->enabledParsers & types::TABLE_PARSER) != 0;
    while (hasNext) {
      std::string line = std::move(nextLine);
      hasNext = readNext();
      if (tablesEnabled &&
          (!currentBlockParser || dynamic_cast<ParagraphParser *>(currentBlockParser.get()))) {
        PipeTable table;
        const auto cells = PipeTable::SplitRow(line);
        if (!cells.empty() && dynamic_cast<ParagraphParser *>(getBlockParserForLine(line).get())) {
          const bool multiline = hasNext && table.Start(cells, PipeTable::SplitRow(nextLine));
          const auto first = line.find_first_not_of(" \t");
          const auto last = line.find_last_not_of(" \t");
          const bool flattened = !multiline && line[first] == '|' && line[last] == '|' &&
                                 table.StartFlattened(cells);
          if (multiline || flattened) {
            if (currentBlockParser) {
              std::string closingLine;
              currentBlockParser->AddLine(closingLine);
              result += currentBlockParser->GetResult().str();
              currentBlockParser.reset();
            }
            if (multiline) {
              hasNext = readNext(); // Skip the delimiter row.
              while (hasNext) {
                auto row = PipeTable::SplitRow(nextLine);
                if (row.empty() || !dynamic_cast<ParagraphParser *>(getBlockParserForLine(nextLine).get()))
                  break;
                table.AddRow(std::move(row));
                hasNext = readNext();
              }
            }
            result += table.Render([this](std::string &cell) { runLineParser(cell); });
            continue;
          }
        }
      }

      if (!currentBlockParser) {
        currentBlockParser = getBlockParserForLine(line);
      }

      if (currentBlockParser) {
        currentBlockParser->AddLine(line);

        if (currentBlockParser->IsFinished()) {
          result += currentBlockParser->GetResult().str();
          currentBlockParser = nullptr;
        }
      }
    }

    // make sure, that all parsers are finished
    if (currentBlockParser) {
      const bool openCodeBlock = closeOpenCodeBlock && dynamic_cast<CodeBlockParser *>(currentBlockParser.get());
      std::string closingLine = openCodeBlock ? "```" : "";
      currentBlockParser->AddLine(closingLine);
      if (currentBlockParser->IsFinished()) {
        result += currentBlockParser->GetResult().str();
        currentBlockParser = nullptr;
      }
    }

    return result;
  }

private:
  std::shared_ptr<ParserConfig> config;
  std::shared_ptr<BreakLineParser> breakLineParser;
  std::shared_ptr<EmphasizedParser> emphasizedParser;
  std::shared_ptr<ImageParser> imageParser;
  std::shared_ptr<InlineCodeParser> inlineCodeParser;
  std::shared_ptr<ItalicParser> italicParser;
  std::shared_ptr<LinkParser> linkParser;
  std::shared_ptr<StrikeThroughParser> strikeThroughParser;
  std::shared_ptr<StrongParser> strongParser;

  // block parser have to run before
  void runLineParser(std::string &line) const {
    // Attention! ImageParser has to be before LinkParser
    if (this->imageParser) {
      this->imageParser->Parse(line);
    }

    if (this->linkParser) {
      this->linkParser->Parse(line);
    }

    // Attention! StrongParser has to be before EmphasizedParser
    if (this->strongParser) {
      this->strongParser->Parse(line);
    }

    if (this->emphasizedParser) {
      this->emphasizedParser->Parse(line);
    }

    if (this->strikeThroughParser) {
      this->strikeThroughParser->Parse(line);
    }

    if (this->inlineCodeParser) {
      this->inlineCodeParser->Parse(line);
    }

    if (this->italicParser) {
      this->italicParser->Parse(line);
    }

    if (this->breakLineParser) {
      this->breakLineParser->Parse(line);
    }
  }

  std::shared_ptr<BlockParser> getBlockParserForLine(const std::string &line) const {
    std::shared_ptr<BlockParser> parser;

    if ((!this->config || (this->config->enabledParsers &
                           maddy::types::CODE_BLOCK_PARSER) != 0) &&
        maddy::CodeBlockParser::IsStartingLine(line)) {
      parser = std::make_shared<maddy::CodeBlockParser>(nullptr, nullptr);
    } else if (this->config &&
               (this->config->enabledParsers & maddy::types::LATEX_BLOCK_PARSER) != 0 &&
               maddy::LatexBlockParser::IsStartingLine(line)) {
      parser = std::make_shared<LatexBlockParser>(nullptr, nullptr);
    } else if ((!this->config || (this->config->enabledParsers &
                                  maddy::types::HEADLINE_PARSER) != 0) &&
               maddy::HeadlineParser::IsStartingLine(line)) {
      if (!this->config || this->config->isHeadlineInlineParsingEnabled) {
        parser = std::make_shared<maddy::HeadlineParser>(
            [this](std::string &line) { this->runLineParser(line); },
            nullptr,
            true);
      } else {
        parser =
            std::make_shared<maddy::HeadlineParser>(nullptr, nullptr, false);
      }
    } else if ((!this->config || (this->config->enabledParsers &
                                  maddy::types::HORIZONTAL_LINE_PARSER) != 0) &&
               maddy::HorizontalLineParser::IsStartingLine(line)) {
      parser = std::make_shared<maddy::HorizontalLineParser>(nullptr, nullptr);
    } else if ((!this->config || (this->config->enabledParsers &
                                  maddy::types::QUOTE_PARSER) != 0) &&
               maddy::QuoteParser::IsStartingLine(line)) {
      parser = std::make_shared<maddy::QuoteParser>(
          [this](std::string &line) { this->runLineParser(line); },
          [this](const std::string &line) { return this->getBlockParserForLine(line); });
    } else if ((!this->config || (this->config->enabledParsers &
                                  maddy::types::TABLE_PARSER) != 0) &&
               maddy::TableParser::IsStartingLine(line)) {
      parser = std::make_shared<maddy::TableParser>(
          [this](std::string &line) { this->runLineParser(line); }, nullptr);
    } else if ((!this->config || (this->config->enabledParsers &
                                  maddy::types::CHECKLIST_PARSER) != 0) &&
               maddy::ChecklistParser::IsStartingLine(line)) {
      parser = this->createChecklistParser();
    } else if ((!this->config || (this->config->enabledParsers &
                                  maddy::types::ORDERED_LIST_PARSER) != 0) &&
               maddy::OrderedListParser::IsStartingLine(line)) {
      parser = this->createOrderedListParser();
    } else if ((!this->config || (this->config->enabledParsers &
                                  maddy::types::UNORDERED_LIST_PARSER) != 0) &&
               maddy::UnorderedListParser::IsStartingLine(line)) {
      parser = this->createUnorderedListParser();
    } else if (this->config &&
               (this->config->enabledParsers & maddy::types::HTML_PARSER) != 0 &&
               maddy::HtmlParser::IsStartingLine(line)) {
      parser = std::make_shared<maddy::HtmlParser>(nullptr, nullptr);
    } else if (maddy::ParagraphParser::IsStartingLine(line)) {
      parser = std::make_shared<maddy::ParagraphParser>(
          [this](std::string &line) { this->runLineParser(line); },
          nullptr,
          (!this->config ||
           (this->config->enabledParsers & maddy::types::PARAGRAPH_PARSER) != 0));
    }

    return parser;
  }

  std::shared_ptr<BlockParser> createChecklistParser() const {
    return std::make_shared<maddy::ChecklistParser>(
        [this](std::string &line) { this->runLineParser(line); },
        [this](const std::string &line) {
          std::shared_ptr<BlockParser> parser;

          if ((!this->config || (this->config->enabledParsers &
                                 maddy::types::CHECKLIST_PARSER) != 0) &&
              maddy::ChecklistParser::IsStartingLine(line)) {
            parser = this->createChecklistParser();
          }

          return parser;
        });
  }

  std::shared_ptr<BlockParser> createOrderedListParser() const {
    return std::make_shared<maddy::OrderedListParser>(
        [this](std::string &line) { this->runLineParser(line); },
        [this](const std::string &line) {
          std::shared_ptr<BlockParser> parser;

          if ((!this->config || (this->config->enabledParsers &
                                 maddy::types::ORDERED_LIST_PARSER) != 0) &&
              maddy::OrderedListParser::IsStartingLine(line)) {
            parser = this->createOrderedListParser();
          } else if ((!this->config || (this->config->enabledParsers &
                                        maddy::types::UNORDERED_LIST_PARSER) != 0) &&
                     maddy::UnorderedListParser::IsStartingLine(line)) {
            parser = this->createUnorderedListParser();
          }

          return parser;
        });
  }

  std::shared_ptr<BlockParser> createUnorderedListParser() const {
    return std::make_shared<maddy::UnorderedListParser>(
        [this](std::string &line) { this->runLineParser(line); },
        [this](const std::string &line) {
          std::shared_ptr<BlockParser> parser;

          if ((!this->config || (this->config->enabledParsers &
                                 maddy::types::ORDERED_LIST_PARSER) != 0) &&
              maddy::OrderedListParser::IsStartingLine(line)) {
            parser = this->createOrderedListParser();
          } else if ((!this->config || (this->config->enabledParsers &
                                        maddy::types::UNORDERED_LIST_PARSER) != 0) &&
                     maddy::UnorderedListParser::IsStartingLine(line)) {
            parser = this->createUnorderedListParser();
          }

          return parser;
        });
  }
}; // class Parser

// -----------------------------------------------------------------------------

} // namespace maddy
