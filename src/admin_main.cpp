// uqportal-admin: does one file change and leaves (src/core/admin.h). uQportal starts it
// through pkexec for a folder that belongs to the administrator; it says why not on stderr.
#include "admin.h"

#include <QCoreApplication>
#include <cstdio>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QStringList args = QCoreApplication::arguments().mid(1);
    if (args.size() < 2) {
        std::fputs("usage: uqportal-admin copy|move FOLDER PATH… | folder|file FOLDER NAME | rename PATH NAME | delete PATH… | snapshots FOLDER\n", stderr);
        return 2;
    }
    const QString error = uqportal::admin::perform(args.first(), args.mid(1));
    if (!error.isEmpty())
        std::fprintf(stderr, "%s\n", qUtf8Printable(error));
    return error.isEmpty() ? 0 : 1;
}
