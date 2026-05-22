/***************************************************************************
 *   Author Alan Crispin aka. crispina                 *
 *   crispinalan@gmail.com                                                    *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program.  If not, see <http://www.gnu.org/licenses/>. *
 ***************************************************************************/
#include "mainwindow.h"

#include <LXQt/SingleApplication>

#include <QCommandLineParser>


int main(int argc, char *argv[])
{
    LXQt::SingleApplication a(argc, argv);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Organizer"));
    const QString versionInfo = QStringLiteral(ORGANIZER_VERSION
                                               "\nliblxqt   " LXQT_VERSION
                                               "\nQt        " QT_VERSION_STR);
    a.setApplicationVersion(versionInfo);
    parser.addVersionOption();
    parser.addHelpOption();
    parser.process(a);

    MainWindow w;
    a.setActivationWindow(&w);
    w.show();
    return a.exec();
}
