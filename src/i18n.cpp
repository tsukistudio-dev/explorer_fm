#include "common.h"
// Built-in Arabic translation (partial: menus, command bar, sidebar, dialogs' main labels).
namespace {
class ArTranslator : public QTranslator {
public:
    QString translate(const char *, const char *src, const char *, int) const override {
        static const QHash<QString, QString> d = {
            {"File","ملف"},{"Back","رجوع"},{"Forward","للأمام"},{"Up","للأعلى"},{"Refresh","تحديث"},{"Search","بحث"},{"Search results","نتائج البحث"},
            {"New","جديد"},{"Cut","قص"},{"Copy","نسخ"},{"Paste","لصق"},{"Rename","إعادة تسمية"},{"Delete","حذف"},{"Sort","ترتيب"},{"View","عرض"},{"Filter","تصفية"},
            {"Details pane","لوحة التفاصيل"},{"Preview pane","لوحة المعاينة"},{"Share","مشاركة"},{"Open with","فتح باستخدام"},{"Open","فتح"},
            {"Home","الرئيسية"},{"Recent","الأخيرة"},{"Pinned","المثبتة"},{"This PC","هذا الكمبيوتر"},{"Trash","سلة المحذوفات"},{"Network","الشبكة"},{"File System","نظام الملفات"},
            {"Drag folders here to pin them","اسحب المجلدات هنا لتثبيتها"},{"Name","الاسم"},{"Date modified","تاريخ التعديل"},{"Date created","تاريخ الإنشاء"},{"Type","النوع"},{"Size","الحجم"},
            {"Permissions","الأذونات"},{"Owner","المالك"},{"Location","الموقع"},{"New folder","مجلد جديد"},{"New file","ملف جديد"},{"New tab","تبويب جديد"},{"New window","نافذة جديدة"},
            {"Close tab","إغلاق التبويب"},{"Duplicate tab","تكرار التبويب"},{"Reopen closed tab","إعادة فتح التبويب المغلق"},{"Properties","خصائص"},{"Undo","تراجع"},{"Redo","إعادة"},
            {"Select none","إلغاء التحديد"},{"Invert selection","عكس التحديد"},{"Show hidden files","إظهار الملفات المخفية"},{"Compress","ضغط"},{"Extract here","استخراج هنا"},{"Extract to folder","استخراج إلى مجلد"},
            {"Delete permanently","حذف نهائي"},{"Empty Trash","إفراغ سلة المحذوفات"},{"Restore","استعادة"},{"Open in new tab","فتح في تبويب جديد"},{"Open in new window","فتح في نافذة جديدة"},
            {"Open in terminal","فتح في الطرفية"},{"Open containing folder","فتح المجلد الحاوي"},{"Copy as path","نسخ كمسار"},{"Duplicate","تكرار"},{"Options","خيارات"},{"Theme","السمة"},
            {"Light","فاتح"},{"Dark","داكن"},{"Accent color","لون التمييز"},{"Density","الكثافة"},{"Compact","مضغوط"},{"Comfortable","مريح"},{"Font size","حجم الخط"},{"Font family...","الخط..."},
            {"Thumbnail size","حجم الصور المصغرة"},{"Single-click to open items","فتح العناصر بنقرة واحدة"},{"Skip","تخطي"},{"Replace","استبدال"},{"Keep Both","الاحتفاظ بالاثنين"},{"Cancel","إلغاء"},
            {"Apply to all","تطبيق على الكل"},{"Replace or Skip Files","استبدال أو تخطي الملفات"},{"Pause","إيقاف مؤقت"},{"Resume","استئناف"},{"Details","التفاصيل"},{"List","قائمة"},{"Tiles","بلاط"},{"Content","المحتوى"},
            {"Extra large icons","أيقونات كبيرة جداً"},{"Large icons","أيقونات كبيرة"},{"Medium icons","أيقونات متوسطة"},{"Small icons","أيقونات صغيرة"},{"Sort by","ترتيب حسب"},{"Ascending","تصاعدي"},{"Descending","تنازلي"},
            {"This folder is empty.","هذا المجلد فارغ."},{"No matching items.","لا توجد عناصر مطابقة."},{"Searching...","جارٍ البحث..."},{"Folder","مجلد"},{"File folder","مجلد ملفات"},{"Quit","خروج"},
            {"Select all\tCtrl+A","تحديد الكل\tCtrl+A"},{"Language","اللغة"},{"Export settings...","تصدير الإعدادات..."},{"Import settings...","استيراد الإعدادات..."},{"Pin to Favorites","تثبيت في المفضلة"},
            {"Unpin from Favorites","إزالة من المفضلة"},{"Unmount","إلغاء التركيب"},{"Safely remove (eject)","إزالة آمنة (إخراج)"},{"Batch rename...","إعادة تسمية مجمّعة..."},{"Include subfolders","تضمين المجلدات الفرعية"},
            {"Case sensitive","مطابقة حالة الأحرف"},{"Search file contents","البحث في محتوى الملفات"},{"Preview","معاينة"},{"Select a file to see its details or preview.","اختر ملفاً لعرض تفاصيله أو معاينته."}
        };
        auto it = d.find(QString::fromUtf8(src)); return it == d.end() ? QString() : it.value();
    }
};
}
void installLanguage(QApplication &app, const QString &lang) {
    if (lang != "ar") return;
    app.installTranslator(new ArTranslator);
    app.setLayoutDirection(Qt::RightToLeft);
}
