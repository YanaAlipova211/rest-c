#pragma once

#include <string>
#include <vector>
#include <utility>
#include "variant_mine.hpp"

// Отдельный набор автоматических проверок индивидуального модуля СНИЛС.
// Каждая проверка возвращает true, если фактическое поведение совпало с ожидаемым.
namespace SnilsTests {

    using TestResult = std::pair<std::string, bool>;

    inline TaskVariant::Input valid_input(
        const std::string& number,
        const std::string& mode = "строгий") {
        TaskVariant::Input in{};
        in.nomer_snils = number;
        in.rezhim_proverki = mode;
        return in;
    }

    inline bool validation_fails(const std::string& json) {
        const auto in = TaskVariant::parse(json);
        return !TaskVariant::validate(in).empty();
    }

    inline std::vector<TestResult> run() {
        using namespace TaskVariant;
        std::vector<TestResult> results;

        // 1. Корректный СНИЛС в каноническом формате.
        {
            auto in = parse(R"({"номер_снилс":"112-233-445 95","режим_проверки":"строгий"})");
            auto out = calculate(in);
            results.push_back({"Корректный СНИЛС в строгом формате",
                validate(in).empty() && out.kontrolnoe_chislo == "95" &&
                out.rezultat_proverki == "верна" &&
                out.format_nomera == "корректный"});
        }

        // 2. Неверная контрольная цифра.
        {
            auto in = parse(R"({"номер_снилс":"112-233-445 96","режим_проверки":"строгий"})");
            auto out = calculate(in);
            results.push_back({"Неверная контрольная цифра",
                validate(in).empty() && out.kontrolnoe_chislo == "95" &&
                out.rezultat_proverki == "неверна"});
        }

        // 3. Нулевая сумма и контрольное число 00.
        {
            auto in = parse(R"({"номер_снилс":"000-000-000 00","режим_проверки":"строгий"})");
            auto out = calculate(in);
            results.push_back({"Нулевое значение контрольного числа",
                validate(in).empty() && out.kontrolnoe_chislo == "00" &&
                out.rezultat_proverki == "верна"});
        }

        // 4. Сумма 165, остаток 64.
        {
            auto in = parse(R"({"номер_снилс":"123-456-789 64","режим_проверки":"строгий"})");
            auto out = calculate(in);
            results.push_back({"Расчёт контрольного числа при сумме больше 101",
                validate(in).empty() && out.kontrolnoe_chislo == "64" &&
                out.rezultat_proverki == "верна"});
        }

        // 5. Второй контрольный пример.
        {
            auto in = parse(R"({"nomer_snils":"987-654-321 83","rezhim_proverki":"строгий"})");
            auto out = calculate(in);
            results.push_back({"Альтернативные имена JSON-полей",
                validate(in).empty() && out.kontrolnoe_chislo == "83" &&
                out.rezultat_proverki == "верна"});
        }

        // 6. 11 цифр без разделителей в режиме только_сумма.
        {
            auto in = parse(R"({"номер_снилс":"11223344595","режим_проверки":"только_сумма"})");
            auto out = calculate(in);
            results.push_back({"Номер без разделителей в режиме только_сумма",
                validate(in).empty() && out.kontrolnoe_chislo == "95" &&
                out.rezultat_proverki == "верна" &&
                out.format_nomera == "неканонический"});
        }

        // 7. Разделители в произвольных позициях допустимы в режиме только_сумма.
        {
            auto in = parse(R"({"номер_снилс":"1-12 233-44595","режим_проверки":"только_сумма"})");
            auto out = calculate(in);
            results.push_back({"Произвольное расположение разделителей в режиме только_сумма",
                validate(in).empty() && out.kontrolnoe_chislo == "95" &&
                out.rezultat_proverki == "верна"});
        }

        // 8. Неканоническая запись запрещена в строгом режиме.
        {
            results.push_back({"Отсутствие разделителей в строгом режиме отклоняется",
                validation_fails(R"({"номер_снилс":"11223344595","режим_проверки":"строгий"})")});
        }

        // 9. Недостаточное количество цифр.
        {
            results.push_back({"Номер из 10 цифр отклоняется",
                validation_fails(R"({"номер_снилс":"112-233-445 9","режим_проверки":"только_сумма"})")});
        }

        // 10. Избыточное количество цифр.
        {
            results.push_back({"Номер из 12 цифр отклоняется",
                validation_fails(R"({"номер_снилс":"112233445956","режим_проверки":"только_сумма"})")});
        }

        // 11. Пустое значение номера.
        {
            results.push_back({"Пустой номер отклоняется",
                validation_fails(R"({"номер_снилс":"","режим_проверки":"строгий"})")});
        }

        // 12. Неизвестный режим.
        {
            results.push_back({"Неизвестный режим проверки отклоняется",
                validation_fails(R"({"номер_снилс":"112-233-445 95","режим_проверки":"автоматический"})")});
        }

        // 13. Буква в номере.
        {
            results.push_back({"Буквы в номере отклоняются",
                validation_fails(R"({"номер_снилс":"112-23A-445 95","режим_проверки":"только_сумма"})")});
        }

        // 14. Недопустимый знак в номере.
        {
            results.push_back({"Недопустимый символ в номере отклоняется",
                validation_fails(R"({"номер_снилс":"112.233.445/95","режим_проверки":"только_сумма"})")});
        }

        // 15. Значение номера имеет числовой, а не строковый тип.
        {
            results.push_back({"Числовой тип поля номера отклоняется",
                validation_fails(R"({"номер_снилс":11223344595,"режим_проверки":"только_сумма"})")});
        }

        // 16. Вместо объекта передан JSON-массив.
        {
            results.push_back({"JSON-массив вместо объекта отклоняется",
                validation_fails(R"(["112-233-445 95","строгий"])")});
        }

        // 17. Отсутствует поле номера.
        {
            results.push_back({"Отсутствующее поле номера отклоняется",
                validation_fails(R"({"режим_проверки":"строгий"})")});
        }

        // 18. Отсутствует поле режима.
        {
            results.push_back({"Отсутствующее поле режима отклоняется",
                validation_fails(R"({"номер_снилс":"112-233-445 95"})")});
        }

        // 19. Дублирование поля номера.
        {
            results.push_back({"Повторное поле номера отклоняется",
                validation_fails(R"({"номер_снилс":"112-233-445 95","номер_снилс":"112-233-445 96","режим_проверки":"строгий"})")});
        }

        // 20. Недопустимая escape-последовательность.
        {
            results.push_back({"Некорректная escape-последовательность JSON отклоняется",
                validation_fails(R"({"номер_снилс":"112-233-445 95","режим_проверки":"строгий\q"})")});
        }

        return results;
    }

} // namespace SnilsTests
