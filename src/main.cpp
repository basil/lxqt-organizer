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
#include "lxqtorganizerapplication.h"

#include <QtGlobal>

int main(int argc, char *argv[])
{
    bool cliPrint = false;
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "-print") == 0
                || qstrcmp(argv[i], "-list") == 0
                || qstrcmp(argv[i], "-show") == 0) {
            cliPrint = true;
            break;
        }
    }
    if (cliPrint) {
        qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    }

    LXQtOrganizerApplication application(argc, argv);
    return application.init() ? application.exec() : 0;
}
