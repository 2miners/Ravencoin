// Copyright (c) 2017-2020 The Raven Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "assettreemodel.h"
#include "assettablemodel.h"

#include <QMap>

namespace {

/** Splits an asset name into the root it belongs under and the leaf to show.
 *
 * Restricted ($NAME) and qualifier (#NAME) assets are their own roots: they
 * only look like relatives of NAME. Everything else groups under the text
 * before the first separator, and the leaf keeps its separator so the row
 * still reads as "/GAME" or "#tag" rather than a bare word.
 */
void splitAssetName(const QString &name, QString &root, QString &leaf)
{
    if (name.startsWith('$') || name.startsWith('#')) {
        root = name;
        leaf = name;
        return;
    }

    const int slash = name.indexOf('/');
    const int hash = name.indexOf('#');
    const int tilde = name.indexOf('~');

    int cut = -1;
    for (int pos : {slash, hash, tilde}) {
        if (pos > 0 && (cut < 0 || pos < cut))
            cut = pos;
    }

    if (cut < 0) {
        root = name;
        leaf = name;
    } else {
        root = name.left(cut);
        leaf = name.mid(cut);
    }
}

/** Sub-assets first, then channels, then uniques.
 *
 * Sub-assets usually carry real spendable balances, while uniques are
 * collectibles that sit at quantity 1. Someone scanning for a balance should
 * not have to read past two hundred unique names to find it.
 */
int kindRank(const QString &leaf)
{
    if (leaf.startsWith('/')) return 0;
    if (leaf.startsWith('~')) return 1;
    if (leaf.startsWith('#')) return 2;
    return 3;
}

} // namespace

AssetTreeModel::AssetTreeModel(QObject *parent) :
    QAbstractItemModel(parent),
    rootNode(new Node())
{
}

AssetTreeModel::~AssetTreeModel()
{
    delete rootNode;
}

void AssetTreeModel::setSourceModel(AssetTableModel *sourceModel)
{
    if (source == sourceModel)
        return;

    if (source)
        source->disconnect(this);

    source = sourceModel;

    if (source) {
        // The source rebuilds itself wholesale on balance changes, so mirroring
        // individual row moves would buy nothing. Rebuild on any signal.
        connect(source, &QAbstractItemModel::modelReset, this, &AssetTreeModel::rebuild);
        connect(source, &QAbstractItemModel::rowsInserted, this, &AssetTreeModel::rebuild);
        connect(source, &QAbstractItemModel::rowsRemoved, this, &AssetTreeModel::rebuild);
        connect(source, &QAbstractItemModel::dataChanged, this, &AssetTreeModel::rebuild);
    }

    rebuild();
}

void AssetTreeModel::clear()
{
    qDeleteAll(rootNode->children);
    rootNode->children.clear();
}

void AssetTreeModel::rebuild()
{
    beginResetModel();
    clear();

    if (source) {
        const int rows = source->rowCount(QModelIndex());

        // Group source rows by root name, remembering the order roots first
        // appear so the result does not reshuffle on every rebuild.
        QMap<QString, Node *> roots;
        QList<Node *> rootOrder;

        for (int row = 0; row < rows; ++row) {
            const QModelIndex srcIndex = source->index(row, AssetTableModel::Name);
            const QString name = srcIndex.data(AssetTableModel::AssetNameRole).toString();
            if (name.isEmpty())
                continue;

            QString rootName, leafName;
            splitAssetName(name, rootName, leafName);

            Node *rootEntry = roots.value(rootName, nullptr);
            if (!rootEntry) {
                rootEntry = new Node();
                rootEntry->fullName = rootName;
                rootEntry->displayName = rootName;
                rootEntry->parent = rootNode;
                // Marked as a group for now; if the wallet turns out to hold the
                // root itself, the row below replaces this with the real asset.
                rootEntry->isGroup = true;
                roots.insert(rootName, rootEntry);
                rootOrder.append(rootEntry);
            }

            if (name == rootName) {
                // The wallet holds the root asset itself, so this is a real row.
                rootEntry->sourceRow = row;
                rootEntry->isGroup = false;
                continue;
            }

            Node *child = new Node();
            child->fullName = name;
            child->displayName = leafName;
            child->sourceRow = row;
            child->parent = rootEntry;
            rootEntry->children.append(child);
        }

        for (Node *root : rootOrder) {
            std::stable_sort(root->children.begin(), root->children.end(),
                             [](const Node *a, const Node *b) {
                                 const int ra = kindRank(a->displayName);
                                 const int rb = kindRank(b->displayName);
                                 if (ra != rb)
                                     return ra < rb;
                                 return a->fullName.compare(b->fullName, Qt::CaseInsensitive) < 0;
                             });

            // Collapse a long tail of uniques. They sort last, so they are a
            // contiguous run at the end of the child list.
            int uniqueStart = root->children.size();
            while (uniqueStart > 0 && root->children.at(uniqueStart - 1)->displayName.startsWith('#'))
                --uniqueStart;

            const int uniqueCount = root->children.size() - uniqueStart;
            if (uniqueCount > UNIQUE_SUMMARY_THRESHOLD) {
                Node *summary = new Node();
                summary->fullName = root->fullName + "#";
                summary->isGroup = true;
                summary->groupCount = uniqueCount;
                summary->parent = root;
                // Keep the uniques as the summary's children so they remain
                // reachable — collapsed by default, not hidden.
                for (int i = root->children.size() - 1; i >= uniqueStart; --i) {
                    Node *unique = root->children.takeAt(i);
                    unique->parent = summary;
                    summary->children.prepend(unique);
                }
                root->children.append(summary);
            }

            rootNode->children.append(root);
        }
    }

    endResetModel();
}

AssetTreeModel::Node *AssetTreeModel::nodeFor(const QModelIndex &index) const
{
    if (!index.isValid())
        return rootNode;
    return static_cast<Node *>(index.internalPointer());
}

int AssetTreeModel::sourceRowOf(const QModelIndex &index) const
{
    Node *node = nodeFor(index);
    return node ? node->sourceRow : -1;
}

QModelIndex AssetTreeModel::index(int row, int column, const QModelIndex &parent) const
{
    if (!hasIndex(row, column, parent))
        return QModelIndex();

    Node *parentNode = nodeFor(parent);
    if (!parentNode || row >= parentNode->children.size())
        return QModelIndex();

    return createIndex(row, column, parentNode->children.at(row));
}

QModelIndex AssetTreeModel::parent(const QModelIndex &child) const
{
    if (!child.isValid())
        return QModelIndex();

    Node *node = nodeFor(child);
    if (!node || !node->parent || node->parent == rootNode)
        return QModelIndex();

    Node *grandParent = node->parent->parent;
    const int row = grandParent ? grandParent->children.indexOf(node->parent) : 0;
    return createIndex(row, 0, node->parent);
}

int AssetTreeModel::rowCount(const QModelIndex &parent) const
{
    if (parent.column() > 0)
        return 0;
    Node *node = nodeFor(parent);
    return node ? node->children.size() : 0;
}

int AssetTreeModel::columnCount(const QModelIndex &) const
{
    return 1;
}

QVariant AssetTreeModel::data(const QModelIndex &index, int role) const
{
    Node *node = nodeFor(index);
    if (!node || node == rootNode)
        return QVariant();

    switch (role) {
    case TreeDepthRole: {
        int depth = 0;
        for (Node *walk = node->parent; walk && walk != rootNode; walk = walk->parent)
            ++depth;
        return depth;
    }
    case IsGroupRole:
        return node->isGroup;
    case GroupCountRole:
        return node->groupCount;
    case FullNameRole:
        return node->fullName;
    default:
        break;
    }

    // Summary and header rows hold no asset of their own. Answer the display
    // name and leave every other role empty, so a delegate cannot accidentally
    // paint a quantity or an administrator badge for something that has none.
    if (node->sourceRow < 0) {
        if (role == Qt::DisplayRole) {
            if (node->groupCount > 0)
                return QString("# %1").arg(node->groupCount);
            return node->displayName;
        }
        // Deliberately no AssetNameRole: a header or summary is not an asset,
        // and code that asks for a name would otherwise get one it can act on.
        return QVariant();
    }

    if (!source)
        return QVariant();

    const QModelIndex srcIndex = source->index(node->sourceRow, AssetTableModel::Name);

    // Only the human-facing display string is shortened to the leaf. AssetNameRole
    // keeps the full name, because the context menu identifies the asset to send
    // or reissue by that role — handing it "GAME" instead of "PLAYX/GAME" would
    // point those actions at the wrong asset entirely.
    if (role == Qt::DisplayRole)
        return node->displayName;

    return srcIndex.data(role);
}

Qt::ItemFlags AssetTreeModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;

    Node *node = nodeFor(index);
    if (node && node->isGroup) {
        // Selectable so it can be expanded by keyboard, but not a send target.
        return Qt::ItemIsEnabled;
    }
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}
