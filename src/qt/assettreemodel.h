// Copyright (c) 2017-2020 The Raven Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef RAVEN_QT_ASSETTREEMODEL_H
#define RAVEN_QT_ASSETTREEMODEL_H

#include <QAbstractItemModel>
#include <QList>
#include <QString>

class AssetTableModel;

/** Presents the flat asset list as a tree keyed on the asset name itself.
 *
 * Asset names already encode their hierarchy — ROOT, ROOT/SUB, ROOT#UNIQUE,
 * ROOT~CHANNEL — so the tree follows the name path and nothing else. There are
 * deliberately no "sub-asset"/"unique"/"channel" folders: those would add a
 * click for every family of two or three items and produce empty folders, and
 * the type is already legible from the separator character.
 *
 * Three rules keep it from being worse than the flat list it replaces:
 *   - a root with no descendants stays a single row, with no expander at all,
 *     so an ordinary wallet looks exactly as it does today;
 *   - unique assets collapse into one "# N" summary row past a threshold,
 *     because a collector wallet would otherwise push the RVN balance and the
 *     transaction list off screen;
 *   - restricted ($) and qualifier (#) assets are top-level in their own right.
 *     They merely share a name with a root; the quantities and the rules that
 *     govern them are different, and nesting them reads as "part of PLAYX".
 *
 * Quantities are never aggregated into parents. ROOT and ROOT/SUB are separate
 * assets, so a summed parent row would be a fabricated balance.
 */
class AssetTreeModel : public QAbstractItemModel
{
    Q_OBJECT

public:
    /** Beyond this many uniques under one parent, collapse them into a summary
        row. Small families are easier to just read than to expand. */
    static const int UNIQUE_SUMMARY_THRESHOLD = 12;

    enum TreeRoleIndex {
        /** Depth in the tree, for delegates that indent the name but not the
            amount. Qt's own indentation moves the whole row, which would drag
            the quantity column out of alignment. */
        TreeDepthRole = 200,
        /** True when this row is a grouping header or a unique summary rather
            than an asset the wallet actually holds. Such rows have no amount
            and must not offer send/reissue. */
        IsGroupRole = 201,
        /** Number of items a summary row stands for. */
        GroupCountRole = 202,
        /** Full asset name, even when the row displays only the leaf. */
        FullNameRole = 203
    };

    explicit AssetTreeModel(QObject *parent = nullptr);
    ~AssetTreeModel();

    void setSourceModel(AssetTableModel *sourceModel);
    AssetTableModel *sourceModel() const { return source; }

    /** Row in the source model, or -1 for group headers and summaries. */
    int sourceRowOf(const QModelIndex &index) const;

    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

private Q_SLOTS:
    void rebuild();

private:
    struct Node {
        QString fullName;      // PLAYX/GAME
        QString displayName;   // GAME — the leaf only; the parent supplies context
        int sourceRow = -1;    // -1 for headers and summaries
        bool isGroup = false;
        int groupCount = 0;
        Node *parent = nullptr;
        QList<Node *> children;
        ~Node() { qDeleteAll(children); }
    };

    Node *nodeFor(const QModelIndex &index) const;
    void clear();

    AssetTableModel *source = nullptr;
    Node *rootNode = nullptr;
};

#endif // RAVEN_QT_ASSETTREEMODEL_H
