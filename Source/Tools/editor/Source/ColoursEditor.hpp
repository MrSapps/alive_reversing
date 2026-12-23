#pragma once

#include <QWidget>
#include <functional>
#include <string>
#include "LevelProperties.hpp"

class QLabel;
class QTableWidget;
class QCheckBox;

// The colour tables of a level or of an ender path: which tint the objects of a class are made with in it ("tints") and which palette they load ("palettes"), see the shared LevelColours. Two tables, a
// row per class: a class that has no row has no tint (the object is made as it is). The class is chosen from the classes the games ask a level about, the colour has a swatch and a colour picker, the
// palette is a file of the mod's or the game's data. Every change is one edit through `apply` (the owner makes it an undo step in its own document: the level's or the path's); unknown class names a file
// has are kept and shown.
//
// Everything a click does is a public member that takes plain values (the automation calls them too).
class ColoursEditor final : public QWidget
{
    Q_OBJECT
public:
    explicit ColoursEditor(QWidget* parent = nullptr);

    // What the editor shows, whether it can be changed, and a note on what it is (the marker "overrides the level" of an ender path). `apply` is called with the new tables and the text of the undo step; it
    // returns false if it could not (the tables go back).
    using Apply = std::function<bool(const ColourTables& tables, const QString& text)>;
    void SetSource(const ColourTables& tables, bool editable, const QString& note, Apply apply);
    // Hides everything (no level, no path to edit)
    void Clear();
    // The .pal files a palette can be (names), as the owner finds them (the data roots)
    // The colour change matrix of an effect file (to draw its before and after swatch)
    void SetEffectMatrix(std::function<bool(const QString&, float (&)[3][4])> provider)
    {
        mEffectMatrix = std::move(provider);
    }
    void SetPaletteChoices(std::function<QStringList()> choices)
    {
        mPaletteChoices = std::move(choices);
    }
    // For an ender path that has no colours of its own: a switch that makes it have a copy of the level's (`level`) and removes them again; null when the owner has no such choice
    void SetOverride(bool shown, bool overridden, std::function<void(bool)> toggle);

    bool Editable() const
    {
        return mEditable;
    }
    QString ShownNote() const;
    bool OverrideShown() const;
    bool Overridden() const;
    // What a click on the "this path has colours of its own" box does
    void SetOverrideChecked(bool on);

    const ColourTables& Tables() const
    {
        return mTables;
    }

    bool AddTint(const std::string& tintClass, std::string* error);
    bool SetTint(const std::string& tintClass, int r, int g, int b, std::string* error);
    bool RemoveTint(const std::string& tintClass, std::string* error);
    bool AddPalette(const std::string& tintClass, std::string* error);
    bool SetPalette(const std::string& tintClass, const std::string& file, std::string* error);
    bool RemovePalette(const std::string& tintClass, std::string* error);
    // The class of a row is changed (a rename of the key)
    bool SetTintClass(const std::string& from, const std::string& to, std::string* error);
    bool SetPaletteClass(const std::string& from, const std::string& to, std::string* error);

    // What the tables show: "class", "r", "g", "b" per row, and "class", "file"
    std::vector<std::vector<QString>> ShownTints() const;
    std::vector<std::vector<QString>> ShownPalettes() const;
    // The swatch colour of a row of the tints table (what the cell is painted with)
    QColor SwatchOf(int row) const;

private:
    void Rebuild();
    bool Commit(const ColourTables& tables, const QString& text, std::string* error);
    std::string FreeClass(const std::map<std::string, std::array<u8, 3>>& used) const;
    void PickColour(int row);

    ColourTables mTables;
    bool mEditable = false;
    bool mRebuilding = false;
    Apply mApply;
    std::function<QStringList()> mPaletteChoices;
    std::function<bool(const QString&, float (&)[3][4])> mEffectMatrix;
    std::function<void(bool)> mOverrideToggle;
    QLabel* mNote = nullptr;
    QCheckBox* mOverride = nullptr;
    QWidget* mBody = nullptr;
    QTableWidget* mTints = nullptr;
    QTableWidget* mPalettes = nullptr;
};
