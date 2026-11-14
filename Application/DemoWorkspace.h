/**************************************************************************************************/
/** @file       DemoWorkspace.h
 *  @brief      Read-only model for the Windows synthetic workspace demo
 *  @details    Loads the published Model 1.0 fixture and resolves Board, List, Card, and Label
 *              membership before exposing presentation data to QML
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

#pragma once

//Library Includes
#include <QObject>
#include <QString>
#include <QVariantMap>


/**************************************************************************************************/
/** @class      DemoWorkspace
 *  @brief      Loads one synthetic Plenact Board for the Windows demo
 *  @details    Exposes resolved fixture data to QML without database or service access
 */
/**************************************************************************************************/
class DemoWorkspace : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap board READ board NOTIFY dataChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY dataChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY dataChanged)

public:
    explicit DemoWorkspace(QObject *parent = nullptr);

    bool loadFromFile(const QString &filePath);

    QVariantMap board() const;
    QString errorMessage() const;
    bool ready() const;

signals:
    void dataChanged();

private:
    QVariantMap m_board;
    QString m_errorMessage;
};
