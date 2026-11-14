/**************************************************************************************************/
/** @file       DemoWorkspace.cpp
 *  @brief      Read-only loader for the Model 1.0 synthetic workspace fixture
 *  @details    Resolves ordered Board/List/Card membership and the selected Card's labels and
 *              supported checklist data before handing it to the QML presentation
 *
 *  @author     Justin Reina
 *  @created    11/14/26
 *  @last rev   11/14/26
 *
 *  @section    Legal Disclaimer
 *      (c) 2026 Justin Reina. All rights reserved. All contents of this source file and related
 *      source files are the explicit property of Justin Reina. Do not distribute. Do not copy.
 */
/**************************************************************************************************/

//Standard Library Includes
#include <utility>

//Library Includes
#include <QDate>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLocale>
#include <QSet>
#include <QTime>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

//Project Includes
#include "DemoWorkspace.h"


//File Constants
static constexpr char DATA_MODEL_VERSION[] = "1.0";
static constexpr char DEMO_BOARD_TITLE[]   = "Synthetic board";


namespace {

struct Record
{
    QString id;
    QJsonObject payload;
};


bool setError(QString *error, const QString &message)
{
    *error = message;
    return false;
}


bool readRecords(const QJsonValue &value,
                 const QString &recordType,
                 QVector<Record> *records,
                 QString *error,
                 const QString &context)
{
    if (!value.isArray()) {
        return setError(error, QStringLiteral("%1 must be an array.").arg(context));
    }

    QSet<QString> seenIDs;
    const QJsonArray jsonRecords = value.toArray();

    for (qsizetype index = 0; index < jsonRecords.size(); ++index) {
        const QJsonValue value = jsonRecords.at(index);

        if (!value.isObject()) {
            return setError(error,
                            QStringLiteral("%1 record %2 must be an object.")
                                .arg(context)
                                .arg(index));
        }

        const QJsonObject object = value.toObject();
        const QString actualType = object.value(QStringLiteral("record_type")).toString();
        const QString id = object.value(QStringLiteral("id")).toString();
        const QJsonValue payloadValue = object.value(QStringLiteral("payload"));

        if (actualType != recordType || id.isEmpty() || !payloadValue.isObject()) {
            return setError(error,
                            QStringLiteral("%1 record %2 is missing a valid type, ID, or payload.")
                                .arg(context)
                                .arg(index));
        }

        if (seenIDs.contains(id)) {
            return setError(error,
                            QStringLiteral("%1 contains duplicate record ID %2.")
                                .arg(context, id));
        }

        seenIDs.insert(id);
        records->append({id, payloadValue.toObject()});
    }

    return true;
}


bool readRequiredString(const QJsonObject &object,
                        const QString &key,
                        QString *output,
                        QString *error,
                        const QString &context)
{
    const QJsonValue value = object.value(key);

    if (!value.isString()) {
        return setError(error,
                        QStringLiteral("%1 is missing the string field '%2'.")
                            .arg(context, key));
    }

    *output = value.toString();
    return true;
}


bool readOptionalString(const QJsonObject &object,
                        const QString &key,
                        QString *output,
                        QString *error,
                        const QString &context)
{
    const QJsonValue value = object.value(key);

    if (value.isNull() || value.isUndefined()) {
        output->clear();
        return true;
    }

    if (!value.isString()) {
        return setError(error,
                        QStringLiteral("%1 field '%2' must be a string or null.")
                            .arg(context, key));
    }

    *output = value.toString();
    return true;
}


bool readStringArray(const QJsonValue &value,
                     QStringList *output,
                     QString *error,
                     const QString &context)
{
    if (!value.isArray()) {
        return setError(error, QStringLiteral("%1 must be an array.").arg(context));
    }

    QSet<QString> seenValues;
    const QJsonArray array = value.toArray();

    for (qsizetype index = 0; index < array.size(); ++index) {
        const QJsonValue entry = array.at(index);

        if (!entry.isString() || entry.toString().isEmpty()) {
            return setError(error,
                            QStringLiteral("%1 entry %2 must be a non-empty string.")
                                .arg(context)
                                .arg(index));
        }

        if (seenValues.contains(entry.toString())) {
            return setError(error,
                            QStringLiteral("%1 contains duplicate value %2.")
                                .arg(context, entry.toString()));
        }

        seenValues.insert(entry.toString());
        output->append(entry.toString());
    }

    return true;
}


bool readRequiredBoolean(const QJsonObject &object,
                         const QString &key,
                         bool *output,
                         QString *error,
                         const QString &context)
{
    const QJsonValue value = object.value(key);

    if (!value.isBool()) {
        return setError(error,
                        QStringLiteral("%1 is missing the Boolean field '%2'.")
                            .arg(context, key));
    }

    *output = value.toBool();
    return true;
}


bool parseDateValue(const QJsonValue &value,
                    QVariantMap *output,
                    QString *error,
                    const QString &context)
{
    output->clear();

    if (value.isNull()) {
        return true;
    }

    if (!value.isObject()) {
        return setError(error, QStringLiteral("%1 must be an object or null.").arg(context));
    }

    const QJsonObject object = value.toObject();
    QString kind;

    if (!readRequiredString(object, QStringLiteral("kind"), &kind, error, context)) {
        return false;
    }

    QString rawValue;
    QString timeZone;
    QDate date;
    QTime time;

    if (kind == QStringLiteral("date")) {
        if (!readRequiredString(object, QStringLiteral("date"), &rawValue, error, context)) {
            return false;
        }

        date = QDate::fromString(rawValue, Qt::ISODate);

        if (!date.isValid() || date.toString(Qt::ISODate) != rawValue) {
            return setError(error,
                            QStringLiteral("%1 has an invalid ISO date '%2'.")
                                .arg(context, rawValue));
        }
    } else if (kind == QStringLiteral("date_and_time")) {
        if (!readRequiredString(object,
                                QStringLiteral("local_date_time"),
                                &rawValue,
                                error,
                                context)
            || !readRequiredString(object,
                                   QStringLiteral("time_zone"),
                                   &timeZone,
                                   error,
                                   context)) {
            return false;
        }

        if (rawValue.size() < 19 || rawValue.at(10) != QLatin1Char('T')) {
            return setError(error,
                            QStringLiteral("%1 has an invalid local date-time '%2'.")
                                .arg(context, rawValue));
        }

        if (timeZone.isEmpty()) {
            return setError(error,
                            QStringLiteral("%1 is missing its time zone.")
                                .arg(context));
        }

        const QString dateValue = rawValue.left(10);
        const QString timeValue = rawValue.mid(11);
        date = QDate::fromString(dateValue, Qt::ISODate);
        time = QTime::fromString(timeValue, QStringLiteral("HH:mm:ss.zzz"));

        if (!time.isValid()) {
            time = QTime::fromString(timeValue, QStringLiteral("HH:mm:ss"));
        }

        if (!date.isValid() || date.toString(Qt::ISODate) != dateValue || !time.isValid()) {
            return setError(error,
                            QStringLiteral("%1 has an invalid local date-time '%2'.")
                                .arg(context, rawValue));
        }
    } else if (kind == QStringLiteral("time")) {
        if (!readRequiredString(object, QStringLiteral("time"), &rawValue, error, context)) {
            return false;
        }

        time = QTime::fromString(rawValue, QStringLiteral("HH:mm:ss.zzz"));

        if (!time.isValid()) {
            time = QTime::fromString(rawValue, QStringLiteral("HH:mm:ss"));
        }

        if (!time.isValid()) {
            return setError(error,
                            QStringLiteral("%1 has an invalid ISO time '%2'.")
                                .arg(context, rawValue));
        }
    } else {
        return setError(error,
                        QStringLiteral("%1 uses unsupported date kind '%2'.")
                            .arg(context, kind));
    }

    const QLocale locale;
    QString display;

    if (date.isValid()) {
        display = locale.toString(date, QLocale::LongFormat);
    }

    if (time.isValid()) {
        if (!display.isEmpty()) {
            display.append(QStringLiteral(" · "));
        }

        display.append(locale.toString(time, QLocale::ShortFormat));
    }

    *output = {
        {QStringLiteral("kind"), kind},
        {QStringLiteral("display"), display},
        {QStringLiteral("timeZone"), timeZone},
        {QStringLiteral("rawValue"), rawValue}
    };

    return true;
}


bool parseChecklists(const QJsonValue &value,
                     QVariantList *output,
                     QString *summary,
                     QString *error,
                     const QString &context)
{
    if (!value.isArray()) {
        return setError(error, QStringLiteral("%1 must be an array.").arg(context));
    }

    const QJsonArray checklists = value.toArray();

    for (qsizetype checklistIndex = 0; checklistIndex < checklists.size(); ++checklistIndex) {
        const QJsonValue checklistValue = checklists.at(checklistIndex);

        if (!checklistValue.isObject()) {
            return setError(error,
                            QStringLiteral("%1 entry %2 must be an object.")
                                .arg(context)
                                .arg(checklistIndex));
        }

        const QJsonObject checklist = checklistValue.toObject();
        QString title;

        if (!readRequiredString(checklist,
                                QStringLiteral("title"),
                                &title,
                                error,
                                context)) {
            return false;
        }

        const QJsonValue itemsValue = checklist.value(QStringLiteral("items"));

        if (!itemsValue.isArray()) {
            return setError(error,
                            QStringLiteral("%1 checklist '%2' must contain an items array.")
                                .arg(context, title));
        }

        QVariantList items;
        QStringList summaryItems;
        const QJsonArray jsonItems = itemsValue.toArray();

        for (qsizetype itemIndex = 0; itemIndex < jsonItems.size(); ++itemIndex) {
            const QJsonValue itemValue = jsonItems.at(itemIndex);

            if (!itemValue.isObject()) {
                return setError(error,
                                QStringLiteral("%1 checklist '%2' item %3 must be an object.")
                                    .arg(context, title)
                                    .arg(itemIndex));
            }

            const QJsonObject item = itemValue.toObject();
            QString itemTitle;
            bool completed = false;

            if (!readRequiredString(item,
                                    QStringLiteral("title"),
                                    &itemTitle,
                                    error,
                                    context)
                || !readRequiredBoolean(item,
                                        QStringLiteral("completed"),
                                        &completed,
                                        error,
                                        context)) {
                return false;
            }

            QString kind;
            const QJsonValue contentValue = item.value(QStringLiteral("content"));

            if (!contentValue.isObject()) {
                return setError(error,
                                QStringLiteral("%1 checklist item is missing content.")
                                    .arg(context));
            }

            if (!readRequiredString(contentValue.toObject(),
                                    QStringLiteral("kind"),
                                    &kind,
                                    error,
                                    context)) {
                return false;
            }

            QString kindLabel;

            if (kind == QStringLiteral("standard")) {
                kindLabel = QStringLiteral("Action");
            } else if (kind == QStringLiteral("linked_card")) {
                kindLabel = QStringLiteral("Linked card");
            } else if (kind == QStringLiteral("action_detail")) {
                kindLabel = QStringLiteral("Action detail");
            } else if (kind == QStringLiteral("web_link")) {
                kindLabel = QStringLiteral("Web link");
            } else {
                return setError(error,
                                QStringLiteral("%1 uses unsupported checklist content '%2'.")
                                    .arg(context, kind));
            }

            items.append(QVariantMap{
                {QStringLiteral("title"), itemTitle},
                {QStringLiteral("completed"), completed},
                {QStringLiteral("kindLabel"), kindLabel}
            });
            summaryItems.append(QStringLiteral("%1 %2 [%3]")
                                    .arg(completed ? QStringLiteral("✓") : QStringLiteral("○"),
                                         itemTitle,
                                         kindLabel));
        }

        output->append(QVariantMap{
            {QStringLiteral("title"), title},
            {QStringLiteral("items"), items}
        });
        if (!summary->isEmpty()) {
            summary->append(QStringLiteral("\n\n"));
        }
        summary->append(title);
        summary->append(QStringLiteral("\n"));
        summary->append(summaryItems.join(QStringLiteral("\n")));
    }

    return true;
}


bool buildBoard(const QJsonObject &content,
                const QJsonValue &labelsValue,
                QVariantMap *board,
                QString *error)
{
    QVector<Record> collections;
    QVector<Record> lists;
    QVector<Record> cards;
    QVector<Record> labels;

    if (!readRecords(content.value(QStringLiteral("collections")),
                     QStringLiteral("collection"),
                     &collections,
                     error,
                     QStringLiteral("Collections"))
        || !readRecords(content.value(QStringLiteral("lists")),
                        QStringLiteral("list"),
                        &lists,
                        error,
                        QStringLiteral("Lists"))
        || !readRecords(content.value(QStringLiteral("cards")),
                        QStringLiteral("card"),
                        &cards,
                        error,
                        QStringLiteral("Cards"))
        || !readRecords(labelsValue,
                        QStringLiteral("label"),
                        &labels,
                        error,
                        QStringLiteral("Labels"))) {
        return false;
    }

    QHash<QString, QJsonObject> listPayloads;
    QHash<QString, QJsonObject> cardPayloads;
    QHash<QString, QJsonObject> labelPayloads;

    for (const Record &record : lists) {
        listPayloads.insert(record.id, record.payload);
    }

    for (const Record &record : cards) {
        cardPayloads.insert(record.id, record.payload);
    }

    for (const Record &record : labels) {
        labelPayloads.insert(record.id, record.payload);
    }

    const Record *selectedBoard = nullptr;

    for (const Record &record : collections) {
        if (record.payload.value(QStringLiteral("title")).toString()
                == QString::fromLatin1(DEMO_BOARD_TITLE)
            && record.payload.value(QStringLiteral("kind")).toString()
                == QStringLiteral("board")
            && record.payload.value(QStringLiteral("archived")).toBool() == false) {
            selectedBoard = &record;
            break;
        }
    }

    if (selectedBoard == nullptr) {
        return setError(error,
                        QStringLiteral("The active '%1' Board was not found.")
                            .arg(QString::fromLatin1(DEMO_BOARD_TITLE)));
    }

    const QString boardID = selectedBoard->id;
    const QJsonObject boardPayload = selectedBoard->payload;
    QString boardTitle;

    if (!readRequiredString(boardPayload,
                            QStringLiteral("title"),
                            &boardTitle,
                            error,
                            QStringLiteral("Synthetic Board"))) {
        return false;
    }

    QStringList listIDs;

    if (!readStringArray(boardPayload.value(QStringLiteral("list_ids")),
                         &listIDs,
                         error,
                         QStringLiteral("Synthetic Board list_ids"))) {
        return false;
    }

    QVariantList boardLists;

    for (const QString &listID : std::as_const(listIDs)) {
        if (!listPayloads.contains(listID)) {
            return setError(error,
                            QStringLiteral("Board '%1' references missing List %2.")
                                .arg(boardTitle, listID));
        }

        const QJsonObject listPayload = listPayloads.value(listID);
        const QString listContext = QStringLiteral("List %1").arg(listID);
        QString collectionID;
        QString listTitle;
        bool archived = false;

        if (!readRequiredString(listPayload,
                                QStringLiteral("collection_id"),
                                &collectionID,
                                error,
                                listContext)
            || !readRequiredString(listPayload,
                                   QStringLiteral("title"),
                                   &listTitle,
                                   error,
                                   listContext)
            || !readRequiredBoolean(listPayload,
                                    QStringLiteral("archived"),
                                    &archived,
                                    error,
                                    listContext)) {
            return false;
        }

        if (collectionID != boardID || archived) {
            return setError(error,
                            QStringLiteral("Board '%1' has an invalid List membership for '%2'.")
                                .arg(boardTitle, listTitle));
        }

        QStringList cardIDs;

        if (!readStringArray(listPayload.value(QStringLiteral("card_ids")),
                             &cardIDs,
                             error,
                             QStringLiteral("List '%1' card_ids").arg(listTitle))) {
            return false;
        }

        QVariantList listCards;

        for (const QString &cardID : std::as_const(cardIDs)) {
            if (!cardPayloads.contains(cardID)) {
                return setError(error,
                                QStringLiteral("List '%1' references missing Card %2.")
                                    .arg(listTitle, cardID));
            }

            const QJsonObject cardPayload = cardPayloads.value(cardID);
            const QString cardContext = QStringLiteral("Card %1").arg(cardID);
            QString parentListID;
            QString cardTitle;
            QString description;
            QString location;
            bool cardArchived = false;

            if (!readRequiredString(cardPayload,
                                    QStringLiteral("list_id"),
                                    &parentListID,
                                    error,
                                    cardContext)
                || !readRequiredString(cardPayload,
                                       QStringLiteral("title"),
                                       &cardTitle,
                                       error,
                                       cardContext)
                || !readOptionalString(cardPayload,
                                       QStringLiteral("description_override"),
                                       &description,
                                       error,
                                       cardContext)
                || !readOptionalString(cardPayload,
                                       QStringLiteral("location"),
                                       &location,
                                       error,
                                       cardContext)
                || !readRequiredBoolean(cardPayload,
                                        QStringLiteral("archived"),
                                        &cardArchived,
                                        error,
                                        cardContext)) {
                return false;
            }

            if (parentListID != listID || cardArchived) {
                return setError(error,
                                QStringLiteral("List '%1' has an invalid active Card membership for '%2'.")
                                    .arg(listTitle, cardTitle));
            }

            QVariantMap start;
            QVariantMap due;

            if (!parseDateValue(cardPayload.value(QStringLiteral("start")),
                                &start,
                                error,
                                QStringLiteral("Card '%1' start").arg(cardTitle))
                || !parseDateValue(cardPayload.value(QStringLiteral("due")),
                                   &due,
                                   error,
                                   QStringLiteral("Card '%1' due").arg(cardTitle))) {
                return false;
            }

            QStringList labelIDs;

            if (!readStringArray(cardPayload.value(QStringLiteral("label_ids")),
                                 &labelIDs,
                                 error,
                                 QStringLiteral("Card '%1' label_ids").arg(cardTitle))) {
                return false;
            }

            QVariantList cardLabels;
            QStringList labelNames;

            for (const QString &labelID : std::as_const(labelIDs)) {
                if (!labelPayloads.contains(labelID)) {
                    return setError(error,
                                    QStringLiteral("Card '%1' references missing Label %2.")
                                        .arg(cardTitle, labelID));
                }

                const QJsonObject labelPayload = labelPayloads.value(labelID);
                QString labelName;
                QString labelColor;

                if (!readRequiredString(labelPayload,
                                        QStringLiteral("name"),
                                        &labelName,
                                        error,
                                        QStringLiteral("Label %1").arg(labelID))
                    || !readRequiredString(labelPayload,
                                           QStringLiteral("color"),
                                           &labelColor,
                                           error,
                                           QStringLiteral("Label %1").arg(labelID))) {
                    return false;
                }

                cardLabels.append(QVariantMap{
                    {QStringLiteral("id"), labelID},
                    {QStringLiteral("name"), labelName},
                    {QStringLiteral("color"), labelColor}
                });
                labelNames.append(labelName);
            }

            QVariantList checklists;
            QString checklistsText;

            if (!parseChecklists(cardPayload.value(QStringLiteral("checklists")),
                                 &checklists,
                                 &checklistsText,
                                 error,
                                 QStringLiteral("Card '%1' checklists").arg(cardTitle))) {
                return false;
            }

            listCards.append(QVariantMap{
                {QStringLiteral("id"), cardID},
                {QStringLiteral("title"), cardTitle},
                {QStringLiteral("listTitle"), listTitle},
                {QStringLiteral("body"), description},
                {QStringLiteral("location"), location},
                {QStringLiteral("start"), start},
                {QStringLiteral("due"), due},
                {QStringLiteral("labels"), cardLabels},
                {QStringLiteral("labelsText"), labelNames.join(QStringLiteral(" · "))},
                {QStringLiteral("checklists"), checklists},
                {QStringLiteral("checklistsText"), checklistsText}
            });
        }

        boardLists.append(QVariantMap{
            {QStringLiteral("id"), listID},
            {QStringLiteral("title"), listTitle},
            {QStringLiteral("cards"), listCards}
        });
    }

    *board = {
        {QStringLiteral("id"), boardID},
        {QStringLiteral("title"), boardTitle},
        {QStringLiteral("lists"), boardLists}
    };

    return true;
}

} // namespace


/**************************************************************************************************/
/** @fn         DemoWorkspace::DemoWorkspace(QObject *parent)
 *  @brief      Initialize an empty demo workspace
 *  @details    Fixture data is loaded explicitly before the QML engine starts
 */
/**************************************************************************************************/
DemoWorkspace::DemoWorkspace(QObject *parent)
    : QObject(parent)
{
}


/**************************************************************************************************/
/** @fn         bool DemoWorkspace::loadFromFile(const QString &filePath)
 *  @brief      Load and resolve the local synthetic workspace fixture
 *  @details    Rejects malformed or inconsistent fixture data and makes the failure available to
 *              the demo interface without attempting a network or database fallback
 *
 *  @param    [in]  filePath    Path to the checked-in workspace JSON file
 *
 *  @return   (bool) true when the target Board and its supported records were resolved
 */
/**************************************************************************************************/
bool DemoWorkspace::loadFromFile(const QString &filePath)
{
    m_board.clear();
    m_errorMessage.clear();

    QFile file(filePath);

    if (!file.open(QIODevice::ReadOnly)) {
        m_errorMessage = QStringLiteral("Could not open demo workspace file '%1': %2")
                             .arg(filePath, file.errorString());
        emit dataChanged();
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);

    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        m_errorMessage = QStringLiteral("Could not read the demo workspace JSON: %1")
                             .arg(parseError.errorString());
        emit dataChanged();
        return false;
    }

    const QJsonObject root = document.object();

    if (root.value(QStringLiteral("user_data_model_version")).toString()
        != QString::fromLatin1(DATA_MODEL_VERSION)) {
        m_errorMessage = QStringLiteral("The demo requires User Data Model version %1.")
                             .arg(QString::fromLatin1(DATA_MODEL_VERSION));
        emit dataChanged();
        return false;
    }

    const QJsonValue planningValue = root.value(QStringLiteral("planning"));

    if (!planningValue.isObject()
        || !planningValue.toObject().value(QStringLiteral("content")).isObject()) {
        m_errorMessage = QStringLiteral("The demo workspace is missing planning content.");
        emit dataChanged();
        return false;
    }

    const QJsonObject planning = planningValue.toObject();
    const QJsonObject content = planning.value(QStringLiteral("content")).toObject();
    QVariantMap board;
    QString error;

    if (!buildBoard(content, root.value(QStringLiteral("labels")), &board, &error)) {
        m_errorMessage = error;
        emit dataChanged();
        return false;
    }

    m_board = board;
    emit dataChanged();
    return true;
}


/**************************************************************************************************/
/** @fn         QVariantMap DemoWorkspace::board(void) const
 *  @brief      Return the resolved synthetic Board for QML
 *  @return   (QVariantMap) Board identity, title, and ordered Lists
 */
/**************************************************************************************************/
QVariantMap DemoWorkspace::board() const
{
    return m_board;
}


/**************************************************************************************************/
/** @fn         QString DemoWorkspace::errorMessage(void) const
 *  @brief      Return the visible load error, if fixture loading failed
 *  @return   (QString) reason the local demo workspace could not be loaded
 */
/**************************************************************************************************/
QString DemoWorkspace::errorMessage() const
{
    return m_errorMessage;
}


/**************************************************************************************************/
/** @fn         bool DemoWorkspace::ready(void) const
 *  @brief      Report whether the synthetic Board was loaded successfully
 *  @return   (bool) true when QML can present the Board
 */
/**************************************************************************************************/
bool DemoWorkspace::ready() const
{
    return !m_board.isEmpty();
}
