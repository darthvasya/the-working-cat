import CatCore
import Foundation

/// UI strings: Russian when the system prefers Russian, English otherwise.
enum Strings {
    private static let russian = Locale.preferredLanguages.first?.hasPrefix("ru") ?? false
    static func pick(_ en: String, _ ru: String) -> String { russian ? ru : en }

    static let statistics = pick("Cat Diary", "Дневник котика")
    static let diaryConsent = pick(
        """
        The cat will count key presses, clicks, scrolls and head pats for every day. \
        Only the totals are stored, in a file on this computer; the text and the order of the keys are not.

        Characters of passwords can get into the totals too, so the key ranking appears and is saved \
        only after \(CAT_STATS_RANKING_MIN) characters typed in a day.
        """,
        """
        Котик будет считать нажатия, клики, прокрутки и поглаживания за каждый день. \
        Хранятся только итоги, в файле на этом компьютере; ни текста, ни порядка нажатий в них нет.

        Символы паролей тоже могут попасть в общий счёт, поэтому рейтинг клавиш появляется и сохраняется, \
        только когда за день набрано \(CAT_STATS_RANKING_MIN) символов.
        """)
    static let rankingNotReady = pick(
        "The ranking appears after \(CAT_STATS_RANKING_MIN) characters typed in a day,\nso that it cannot give a password away.",
        "Рейтинг появится, когда за день набрано \(CAT_STATS_RANKING_MIN) символов,\nчтобы по нему нельзя было узнать пароль.")

    static let size = pick("Size", "Размер")
    static let alwaysOnTop = pick("Always on Top", "Поверх всех окон")
    static let moveToCorner = pick("Move to Corner", "Вернуть в угол")
    static let randomCat = pick("Random Cat", "Случайный котик")
    static let leftHanded = pick("Left-Handed", "Левша")
    static let bubbles = pick("Key Names", "Названия клавиш")
    /// In the order of CAT_BUBBLES_*.
    static let bubbleModes = [pick("Off", "Выкл"), pick("Clouds", "Облачка"), pick("Flying Letters", "Взлетающие буквы")]
    static let keyIcons = pick("Icons Instead of Words", "Значки вместо слов")
    /// Letter sizes 1, 2, 3, 4.
    static let letterSize = pick("Letter Size", "Размер букв")
    static let letterSizes = [pick("Small", "Мелкие"), pick("Medium", "Средние"),
                              pick("Large", "Крупные"), pick("Huge", "Огромные")]
    static let letterColor = pick("Letter Colour", "Цвет букв")
    static let style = pick("Drawing Style", "Стиль рисунка")
    /// In the order of CAT_STYLE_*.
    static let styles = [pick("Pixel", "Пиксельный"), pick("Cartoon", "Мультяшный"),
                         pick("Pencil Sketch", "Карандаш")]
    static let cat = pick("Cat", "Котик")
    static let workplace = pick("Workplace", "Рабочее место")
    static let window = pick("Window", "Окно")
    static let show = pick("Show", "Показывать")
    static let view = pick("View", "Вид")
    /// Off and on for cat_set_perspective().
    static let views = [pick("From Above", "Сверху"), pick("In Perspective", "В перспективе")]
    static let desk = pick("Desk", "Стол")
    static let deskLengthItem = pick("Length…", "Длина…")
    static let mouse = pick("Mouse", "Мышка")
    static let pad = pick("Mouse Pad", "Коврик")
    static let eyes = pick("Eyes", "Глаза")
    static let whiskers = pick("Whiskers", "Усы")
    static let tuning = pick("Fine Tuning", "Тонкие настройки")
    static let tuningItem = pick("Fine Tuning…", "Тонкие настройки…")
    static let tuningHint = pick("Any numbers within the ranges, fractions too.",
                                 "Любые числа из диапазона, можно дробные.")
    static let mouseHold = pick("Let go of the mouse after, s", "Отпускать мышь через, с")
    static let mouseHoldRange = pick("0.1 – 60", "0,1 – 60")
    static let mouseHoldError = pick("Let go of the mouse: enter a number from 0.1 to 60.",
                                     "Отпускать мышь: введите число от 0,1 до 60.")
    static let sleepAfter = pick("Fall asleep after, s", "Засыпать через, с")
    static let sleepAfterRange = pick("5 – 3600, 0 = never", "5 – 3600, 0 — никогда")
    static let sleepAfterError = pick("Fall asleep: enter 0 (never) or a number from 5 to 3600.",
                                      "Засыпать: введите 0 (никогда) или число от 5 до 3600.")
    static let deskLength = pick("Desk length, %", "Длина стола, %")
    static let deskLengthRange = pick("60 – 300, 100 = usual", "60 – 300, обычная — 100")
    static let deskLengthError = pick("Desk length: enter a number from 60 to 300.",
                                      "Длина стола: введите число от 60 до 300.")
    static let eyeSize = pick("Eye size, %", "Размер глаз, %")
    static let eyeSizeRange = pick("50 – 200, 100 = usual", "50 – 200, обычный — 100")
    static let eyeSizeError = pick("Eye size: enter a number from 50 to 200.",
                                   "Размер глаз: введите число от 50 до 200.")
    static let ok = pick("OK", "ОК")
    static let cancel = pick("Cancel", "Отмена")
    /// A number the way people write it here: "1.5" or "1,5", no trailing zeros.
    static func number(_ value: Double) -> String {
        let text = value == value.rounded() ? String(Int(value)) : String(format: "%g", value)
        return russian ? text.replacingOccurrences(of: ".", with: ",") : text
    }
    /// Reads a number typed with either a dot or a comma.
    static func parseNumber(_ text: String) -> Double? {
        Double(text.trimmingCharacters(in: .whitespaces).replacingOccurrences(of: ",", with: "."))
    }
    static let rest = pick("Paws at Rest", "Лапки в покое")
    /// In the order of CAT_REST_*.
    static func restNames(leftHanded: Bool) -> [String] {
        let key = leftHanded ? "O" : "W"
        return [pick("Typing: on D and K", "Печатает: на D и K"), pick("On the Mouse and \(key)", "На мышке и на \(key)")]
    }
    static let figure = pick("Figure", "Фигура")
    /// In the order of CAT_BODY_*.
    static let figures = [pick("Classic", "Классический"), pick("Kitten", "Котёнок"),
                          pick("Slender", "Изящный"), pick("Fluffy", "Пушистый"), pick("Upright", "Как человек")]
    static let outline = pick("Outline", "Контур")
    /// In the order of CAT_OUTLINE_*.
    static let outlines = [pick("Normal", "Обычный"), pick("Thin", "Тонкий"), pick("Thick", "Толстый"),
                           pick("Tinted", "В цвет"), pick("Sticker", "Наклейка"), pick("None", "Без контура")]
    static let coat = pick("Coat", "Окрас")
    /// In the order of CAT_COAT_*.
    static let coats = [
        pick("Ginger", "Рыжий"), pick("Grey Tabby", "Серый полосатый"), pick("Black", "Чёрный"),
        pick("Tuxedo", "Смокинг"), pick("White", "Белый"), pick("Siamese", "Сиамский"),
        pick("Vantablack", "Ванта-чёрный"), pick("Calico", "Трёхцветный"),
        pick("Street Tabby", "Дворовый"),
    ]
    /// Colours of the parts in the order of CAT_PART_*, choices in the core's order.
    static let colors: [[String]] = [
        /* eyes */ [pick("Coat's", "По окрасу"), pick("Dark", "Тёмные"), pick("Yellow", "Жёлтые"),
                    pick("Green", "Зелёные"), pick("Blue", "Голубые"), pick("Amber", "Янтарные"), pick("Odd", "Разные")],
        /* whiskers */ [pick("Coat's", "По окрасу"), pick("Dark", "Тёмные"), pick("White", "Белые"),
                        pick("Silver", "Серебристые"), pick("Gold", "Золотые"), pick("None", "Без усов")],
        /* desk */ [pick("Wood", "Дерево"), pick("Dark Wood", "Тёмное дерево"), pick("White", "Белый"),
                    pick("Grey", "Серый"), pick("Pink", "Розовый"), pick("Mint", "Мятный")],
        /* keyboard */ [pick("Slate", "Графитовая"), pick("White", "Белая"), pick("Black", "Чёрная"),
                        pick("Pink", "Розовая"), pick("Mint", "Мятная"), pick("Retro", "Ретро")],
        /* mouse */ [pick("Slate", "Графитовая"), pick("White", "Белая"), pick("Black", "Чёрная"),
                     pick("Pink", "Розовая"), pick("Mint", "Мятная"), pick("Red", "Красная")],
        /* pad */ [pick("Blue", "Синий"), pick("Red", "Красный"), pick("Green", "Зелёный"),
                   pick("Purple", "Фиолетовый"), pick("Black", "Чёрный"), pick("Pink", "Розовый")],
        /* letters */ [pick("Automatic", "Авто"), pick("Black", "Чёрные"), pick("White", "Белые"),
                       pick("Yellow", "Жёлтые"), pick("Pink", "Розовые"), pick("Blue", "Голубые"),
                       pick("Green", "Зелёные"), pick("Coat's", "Под окрас"), pick("Custom…", "Свой цвет…")],
    ]
    static let keyboard = pick("Keyboard", "Клавиатура")
    static let keyboardSimple = pick("Simple", "Упрощённая")
    static let keyboardFull = pick("Full", "Полная")
    static let allowKeyboard = pick("Allow Keyboard Access…", "Разрешить доступ к клавиатуре…")
    static let launchAtLogin = pick("Launch at Login", "Запускать при входе в систему")
    static let launchAtLoginError = pick("Could not change launching at login", "Не удалось изменить запуск при входе")
    static let quit = pick("Quit The Working Cat", "Выйти")
}
