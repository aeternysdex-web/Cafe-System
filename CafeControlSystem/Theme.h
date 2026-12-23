#pragma once
#include <QApplication>
#include <QColor>
#include <QGuiApplication>
#include <QLatin1String>
#include <QPalette>
#include <QString>
#include <QStyleHints>
#include <array>
#include <cmath>
#include <utility>

namespace Theme {

    inline constexpr const char* pistachioCream = "#D5D582";
    inline constexpr const char* crispyRaspberry = "#DF3353";
    inline constexpr const char* caramelCrust = "#C48346";
    inline constexpr const char* almondCream = "#F3D2A9";
    inline constexpr const char* chocolateMousse = "#603A2E";
    inline constexpr const char* berryJam = "#7D2333";

    inline constexpr int categoryPaletteSize = 10;
    inline constexpr std::array<const char*, categoryPaletteSize> categoryPalette = {
        "#8296B5", "#B4A0BD", "#E8A98D", "#D97983", "#E8B66F",
        "#9BA98B", "#A6C5B1", "#986B89", "#AD896D", "#D8D58B"
    };

    inline constexpr const char* background = almondCream;
    inline constexpr const char* surface = "#FBF1E0";
    inline constexpr const char* topBar = chocolateMousse;
    inline constexpr const char* onTopBar = almondCream;
    inline constexpr const char* accent = crispyRaspberry;
    inline constexpr const char* accentHover = "#C42A48";
    inline constexpr const char* accentPressed = berryJam;
    inline constexpr const char* accentDisabled = "#EBB5BE";
    inline constexpr const char* onAccent = "#FFFFFF";
    inline constexpr const char* secondary = caramelCrust;
    inline constexpr const char* text = chocolateMousse;
    inline constexpr const char* onLight = "#2B1A14";
    inline constexpr const char* textMuted = "#6E4E3C";

    inline constexpr const char* surfaceAlt = "#F6E5CB";
    inline constexpr const char* headerBg = "#EBCBA0";
    inline constexpr const char* border = "#D9B88C";
    inline constexpr const char* borderStrong = "#B98F63";
    inline constexpr const char* divider = "#EBD3B0";
    inline constexpr const char* hover = "#F7E6CC";
    inline constexpr const char* pressed = "#EBCBA0";
    inline constexpr const char* selection = "#EBC796";
    inline constexpr const char* tabHover = "#EAC59A";
    inline constexpr const char* disabledBg = "#EDD9BE";
    inline constexpr const char* disabledText = "#9A8470";
    inline constexpr const char* disabledBorder = "#E0C8A5";
    inline constexpr const char* scrollHandle = "#D3AC7C";

    inline constexpr const char* tableFree = pistachioCream;
    inline constexpr const char* tableFreeLine = "#B5B55E";
    inline constexpr const char* tableBusy = caramelCrust;
    inline constexpr const char* tableBusyLine = "#9E6633";
    inline constexpr const char* tableUnpaid = crispyRaspberry;
    inline constexpr const char* tableUnpaidLine = berryJam;

    inline constexpr const char* success = "#4E6B2F";
    inline constexpr const char* successBg = "#E3EBCF";
    inline constexpr const char* warning = "#7A4F0E";
    inline constexpr const char* warningBg = "#F8E3B8";
    inline constexpr const char* danger = "#9E2B3A";
    inline constexpr const char* dangerBg = "#F6D8D3";
    inline constexpr const char* dangerLine = "#C98A8A";

    inline double luminance(const QColor& color) {
        auto channel = [](double value) {
            value /= 255.0;
            return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
            };
        return 0.2126 * channel(color.red()) + 0.7152 * channel(color.green()) + 0.0722 * channel(color.blue());
    }

    inline double contrastRatio(const QColor& a, const QColor& b) {
        double la = luminance(a);
        double lb = luminance(b);
        if (la < lb) std::swap(la, lb);
        return (la + 0.05) / (lb + 0.05);
    }

    inline QColor textOn(const QColor& backgroundColor) {
        QColor dark(onLight);
        QColor light(onAccent);
        return contrastRatio(backgroundColor, dark) >= contrastRatio(backgroundColor, light) ? dark : light;
    }

    inline QString categoryButtonStyle(const QColor& color, bool selected = false) {
        QColor fore = textOn(color);
        bool lightText = fore.lightness() > 128;
        QColor hoverColor = lightText ? color.darker(112) : color.lighter(108);
        QColor pressedColor = color.darker(125);
        QColor line = color.darker(130);
        QString borderStyle = selected ? QString("3px solid %1").arg(QColor(text).name())
            : QString("1px solid %1").arg(line.name());
        return QString("QPushButton { background: %1; color: %2; border: %6; border-radius: 10px;"
            " font-size: 12pt; font-weight: bold; padding: 18px 10px; text-align: center; }"
            "QPushButton:hover { background: %4; }"
            "QPushButton:pressed { background: %5; }")
            .arg(color.name(), fore.name(), line.name(), hoverColor.name(), pressedColor.name(), borderStyle);
    }

    inline QString categoryLabelStyle(const QColor& color) {
        return QString("background: %1; color: %2; border: 1px solid %3; border-radius: 8px;"
            " padding: 8px 12px; font-size: 12pt; font-weight: bold;")
            .arg(color.name(), textOn(color).name(), color.darker(130).name());
    }

    inline QString styleSheet() {
        QString css = QString::fromUtf8(R"QSS(
QWidget { color: @text@; }
QWidget:disabled { color: @disabledText@; }
QMainWindow, QDialog, QMessageBox, QInputDialog { background: @background@; }
QLabel { background: transparent; }
QToolTip { background: @surface@; color: @text@; border: 1px solid @borderStrong@; padding: 4px; }

QMenuBar { background: @background@; }
QMenuBar::item { padding: 6px 12px; background: transparent; }
QMenuBar::item:selected { background: @tabHover@; border-radius: 6px; }
QMenu { background: @surface@; border: 1px solid @borderStrong@; padding: 4px; }
QMenu::item { padding: 7px 26px; border-radius: 4px; }
QMenu::item:selected { background: @selection@; color: @text@; }
QMenu::separator { height: 1px; background: @divider@; margin: 4px 8px; }

QFrame#topBar { background: @topBar@; border-radius: 10px; }
QFrame#topBar QLabel { color: @onTopBar@; font-weight: bold; }

QTabWidget::pane { border: 1px solid @border@; border-radius: 8px; background: @background@; top: -1px; }
QTabBar::tab { background: transparent; color: @textMuted@; padding: 9px 22px; margin-right: 4px;
               border-top-left-radius: 8px; border-top-right-radius: 8px; }
QTabBar::tab:hover:!selected { background: @tabHover@; color: @text@; }
QTabBar::tab:selected { background: @topBar@; color: @onTopBar@; font-weight: bold; }

QGroupBox { background: @surface@; border: 1px solid @border@; border-radius: 10px;
            margin-top: 14px; padding: 12px 8px 8px 8px; }
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 14px;
                   padding: 0 6px; color: @accent@; background: @surface@; }
QGroupBox:disabled { background: @disabledBg@; }
QGroupBox::title:disabled { background: @disabledBg@; color: @disabledText@; }

QPushButton { background: @surface@; color: @text@; border: 1px solid @borderStrong@;
              border-radius: 6px; padding: 6px 14px; min-height: 20px; }
QPushButton:hover { background: @hover@; border-color: @secondary@; }
QPushButton:pressed { background: @pressed@; }
QPushButton:default { border-color: @accent@; }
QPushButton:disabled { background: @disabledBg@; color: @disabledText@; border-color: @disabledBorder@; }
QPushButton[compact="true"] { padding: 4px 0px; font-weight: bold; }
QPushButton[inTable="true"] { padding: 3px 10px; min-height: 18px; }
QPushButton[back="true"] { font-size: 15pt; font-weight: bold; padding: 2px 14px; }
QPushButton[primary="true"] { background: @accent@; color: @onAccent@; border: 1px solid @accent@; font-weight: bold; }
QPushButton[primary="true"]:hover { background: @accentHover@; border-color: @accentHover@; }
QPushButton[primary="true"]:pressed { background: @accentPressed@; border-color: @accentPressed@; }
QPushButton[primary="true"]:disabled { background: @accentDisabled@; color: @onAccent@; border-color: @accentDisabled@; }
QPushButton[caramel="true"] { background: @secondary@; color: @onLight@; border: 1px solid @tableBusyLine@; font-weight: bold; }
QPushButton[caramel="true"]:hover { background: #D39255; }
QPushButton[caramel="true"]:pressed { background: @tableBusyLine@; color: @onAccent@; }
QPushButton[danger="true"] { background: @surface@; color: @danger@; border: 1px solid @dangerLine@; }
QPushButton[danger="true"]:hover { background: @dangerBg@; border-color: @danger@; }
QPushButton[danger="true"]:pressed { background: #EFC3BC; }
QPushButton[danger="true"]:disabled { background: @disabledBg@; color: @disabledText@; border-color: @disabledBorder@; }
QDialogButtonBox QPushButton, QMessageBox QPushButton { min-width: 96px; }

QPushButton[tableStatus="free"]     { background: @tableFree@; color: @onLight@; border: 2px solid @tableFreeLine@;
                                      border-radius: 12px; font-size: 13pt; font-weight: bold; padding: 20px 10px; }
QPushButton[tableStatus="occupied"] { background: @tableBusy@; color: @onLight@; border: 2px solid @tableBusyLine@;
                                      border-radius: 12px; font-size: 13pt; font-weight: bold; padding: 20px 10px; }
QPushButton[tableStatus="unpaid"]   { background: @tableUnpaid@; color: @onAccent@; border: 2px solid @tableUnpaidLine@;
                                      border-radius: 12px; font-size: 13pt; font-weight: bold; padding: 20px 10px; }
QPushButton[tableStatus]:hover      { border-color: @text@; }
QPushButton[dots="true"] { background: transparent; border: none; font-size: 16pt; font-weight: bold;
                           padding: 0px 8px; color: @onLight@; }
QPushButton[dots="true"]:hover { background: rgba(255, 255, 255, 70); border-radius: 6px; }
QPushButton[dots="true"][dotsStatus="unpaid"] { color: @onAccent@; }
QLabel[legend="free"], QLabel[legend="occupied"], QLabel[legend="unpaid"] {
    min-width: 18px; max-width: 18px; min-height: 18px; max-height: 18px; border-radius: 5px; }
QLabel[legend="free"]     { background: @tableFree@; border: 1px solid @tableFreeLine@; }
QLabel[legend="occupied"] { background: @tableBusy@; border: 1px solid @tableBusyLine@; }
QLabel[legend="unpaid"]   { background: @tableUnpaid@; border: 1px solid @tableUnpaidLine@; }

QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit {
    background: @surface@; border: 1px solid @borderStrong@; border-radius: 6px; padding: 5px 8px;
    selection-background-color: @secondary@; selection-color: @onLight@; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus {
    border: 1px solid @accent@; }
QLineEdit:read-only { background: @surfaceAlt@; color: @textMuted@; }
QLineEdit:disabled, QSpinBox:disabled, QComboBox:disabled { background: @disabledBg@; border-color: @disabledBorder@; }
QComboBox QAbstractItemView { background: @surface@; border: 1px solid @borderStrong@;
    selection-background-color: @selection@; selection-color: @text@; outline: 0; }
QCheckBox { spacing: 6px; }

QTableWidget, QListWidget { background: @surface@; alternate-background-color: @surfaceAlt@;
    border: 1px solid @border@; border-radius: 8px; gridline-color: @divider@;
    selection-background-color: @selection@; selection-color: @text@; outline: 0; }
QTableWidget::item { padding: 4px 8px; }
QTableWidget::item:selected, QListWidget::item:selected { background: @selection@; color: @text@; }
QListWidget::item:hover:!selected { background: @hover@; }
QHeaderView::section { background: @headerBg@; color: @text@; padding: 8px; border: none;
    border-right: 1px solid @border@; border-bottom: 2px solid @secondary@; font-weight: bold; }
QTableCornerButton::section { background: @headerBg@; border: none; }

QScrollArea { border: none; background: transparent; }
QScrollBar:vertical { background: transparent; width: 12px; margin: 0; }
QScrollBar::handle:vertical { background: @scrollHandle@; border-radius: 5px; min-height: 30px; margin: 2px; }
QScrollBar::handle:vertical:hover { background: @borderStrong@; }
QScrollBar:horizontal { background: transparent; height: 12px; margin: 0; }
QScrollBar::handle:horizontal { background: @scrollHandle@; border-radius: 5px; min-width: 30px; margin: 2px; }
QScrollBar::handle:horizontal:hover { background: @borderStrong@; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
QSplitter::handle { background: transparent; }

QLabel[role="notice"]  { background: @warningBg@; border: 1px solid @secondary@; border-radius: 8px; padding: 8px 10px; }
QLabel[role="info"]    { background: @hover@; border-left: 3px solid @secondary@; border-radius: 6px; padding: 8px 10px; }
QLabel[role="summary"] { background: @surface@; border: 1px solid @border@; border-radius: 8px; padding: 8px 12px; font-weight: bold; }
QLabel[role="total"]   { color: @accent@; font-size: 13pt; font-weight: bold; }
QLabel[role="totalCard"] { background: @surfaceAlt@; border: 1px solid @border@; border-radius: 8px; padding: 8px 14px; }
QLabel[role="heading"] { color: @accent@; font-size: 11pt; font-weight: bold; }
QLabel[role="title"]   { font-size: 13pt; font-weight: bold; }
QLabel[role="success"] { background: @successBg@; color: @success@; border-radius: 6px; padding: 6px 10px; }
QLabel[role="warning"] { background: @warningBg@; color: @warning@; border-radius: 6px; padding: 6px 10px; }
QLabel[role="error"]   { background: @dangerBg@; color: @danger@; border-radius: 6px; padding: 6px 10px; }
)QSS");

        static constexpr std::array<std::pair<const char*, const char*>, 39> tokens = { {
            { "@background@", background },{ "@surface@", surface },{ "@topBar@", topBar },{ "@onTopBar@", onTopBar },
            { "@accentHover@", accentHover },{ "@accentPressed@", accentPressed },{ "@accentDisabled@", accentDisabled },
            { "@accent@", accent },{ "@onAccent@", onAccent },{ "@secondary@", secondary },{ "@text@", text },
            { "@onLight@", onLight },{ "@textMuted@", textMuted },{ "@surfaceAlt@", surfaceAlt },
            { "@headerBg@", headerBg },{ "@borderStrong@", borderStrong },{ "@border@", border },
            { "@divider@", divider },{ "@hover@", hover },{ "@pressed@", pressed },{ "@selection@", selection },
            { "@tabHover@", tabHover },{ "@disabledBg@", disabledBg },{ "@disabledText@", disabledText },
            { "@disabledBorder@", disabledBorder },{ "@scrollHandle@", scrollHandle },
            { "@tableFreeLine@", tableFreeLine },{ "@tableFree@", tableFree },{ "@tableBusyLine@", tableBusyLine },
            { "@tableBusy@", tableBusy },{ "@tableUnpaidLine@", tableUnpaidLine },{ "@tableUnpaid@", tableUnpaid },
            { "@successBg@", successBg },{ "@success@", success },{ "@warningBg@", warningBg },{ "@warning@", warning },
            { "@dangerBg@", dangerBg },{ "@dangerLine@", dangerLine },{ "@danger@", danger }
        } };
        for (const auto& token : tokens)
            css.replace(QLatin1String(token.first), QLatin1String(token.second));
        return css;
    }

    inline void apply(QApplication& app) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        app.styleHints()->setColorScheme(Qt::ColorScheme::Light);
#endif
        QApplication::setStyle("Fusion");

        QPalette palette;
        palette.setColor(QPalette::Window, QColor(background));
        palette.setColor(QPalette::WindowText, QColor(text));
        palette.setColor(QPalette::Base, QColor(surface));
        palette.setColor(QPalette::AlternateBase, QColor(surfaceAlt));
        palette.setColor(QPalette::Text, QColor(text));
        palette.setColor(QPalette::Button, QColor(surface));
        palette.setColor(QPalette::ButtonText, QColor(text));
        palette.setColor(QPalette::Highlight, QColor(selection));
        palette.setColor(QPalette::HighlightedText, QColor(text));
        palette.setColor(QPalette::PlaceholderText, QColor(textMuted));
        palette.setColor(QPalette::ToolTipBase, QColor(surface));
        palette.setColor(QPalette::ToolTipText, QColor(text));
        palette.setColor(QPalette::Link, QColor(accent));
        palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor(disabledText));
        palette.setColor(QPalette::Disabled, QPalette::Text, QColor(disabledText));
        palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(disabledText));
        QApplication::setPalette(palette);

        app.setStyleSheet(styleSheet());
    }

}