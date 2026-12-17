#pragma once
// ============================================================================
// ВАРИАНТ: Верификация контрольных цифр страхового номера (СНИЛС)
// C++17. Интерфейс совместим с src/modules/individual/task.hpp.
// ============================================================================

#include <string>
#include <cctype>
#include <cstddef>
#include "../../json.hpp"

namespace TaskVariant {

    struct Input {
        std::string nomer_snils;
        std::string rezhim_proverki;
        // Заполняется parse(), если JSON имеет неверную структуру или типы.
        std::string parse_error;
    };

    struct Output {
        std::string kontrolnoe_chislo;
        std::string rezultat_proverki;
        std::string format_nomera;
        std::string data_vremya_zaprosa;
    };

    namespace detail {

        inline bool is_digit(char c) {
            return c >= '0' && c <= '9';
        }

        inline std::string digits_only(const std::string& value) {
            std::string result;
            result.reserve(value.size());
            for (char c : value) {
                if (is_digit(c)) {
                    result += c;
                }
            }
            return result;
        }

        // Проверяет каноническую запись XXX-XXX-XXX XX.
        inline bool has_strict_format(const std::string& value) {
            if (value.size() != 14) return false;

            for (std::size_t i = 0; i < value.size(); ++i) {
                const bool digit_position =
                    (i <= 2) || (i >= 4 && i <= 6) ||
                    (i >= 8 && i <= 10) || (i >= 12 && i <= 13);

                if (digit_position && !is_digit(value[i])) return false;
                if ((i == 3 || i == 7) && value[i] != '-') return false;
                if (i == 11 && value[i] != ' ') return false;
            }
            return true;
        }

        inline void append_utf8(std::string& out, unsigned int cp) {
            if (cp <= 0x7F) {
                out += static_cast<char>(cp);
            }
            else if (cp <= 0x7FF) {
                out += static_cast<char>(0xC0 | (cp >> 6));
                out += static_cast<char>(0x80 | (cp & 0x3F));
            }
            else if (cp <= 0xFFFF) {
                out += static_cast<char>(0xE0 | (cp >> 12));
                out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                out += static_cast<char>(0x80 | (cp & 0x3F));
            }
            else {
                out += static_cast<char>(0xF0 | (cp >> 18));
                out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
                out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                out += static_cast<char>(0x80 | (cp & 0x3F));
            }
        }

        // Минимальный разбор JSON-строк для двух ожидаемых полей.
        // Разбирает строковые значения, стандартные escape-последовательности
        // и \uXXXX. Не является универсальной заменой JSON-библиотеки.
        class JsonStringReader {
        public:
            explicit JsonStringReader(const std::string& source)
                : source_(source), pos_(0) {
            }

            bool read_object_fields(std::string& snils,
                std::string& mode,
                std::string& error) {
                skip_ws();
                if (!consume('{')) {
                    error = "тело запроса должно быть JSON-объектом";
                    return false;
                }

                bool got_snils = false;
                bool got_mode = false;

                skip_ws();
                if (consume('}')) {
                    skip_ws();
                    if (pos_ != source_.size()) {
                        error = "лишние данные после JSON-объекта";
                        return false;
                    }
                    return true;
                }

                while (true) {
                    std::string key;
                    if (!read_string(key)) {
                        error = "ожидалось строковое имя поля JSON";
                        return false;
                    }

                    skip_ws();
                    if (!consume(':')) {
                        error = "после имени поля JSON ожидалось ':'";
                        return false;
                    }
                    skip_ws();

                    std::string value;
                    if (!read_string(value)) {
                        error = "поля номера и режима должны иметь строковый тип";
                        return false;
                    }

                    if (key == "номер_снилс" || key == "nomer_snils") {
                        if (got_snils) {
                            error = "поле номера СНИЛС указано несколько раз";
                            return false;
                        }
                        snils = value;
                        got_snils = true;
                    }
                    else if (key == "режим_проверки" ||
                        key == "rezhim_proverki") {
                        if (got_mode) {
                            error = "поле режима проверки указано несколько раз";
                            return false;
                        }
                        mode = value;
                        got_mode = true;
                    }

                    skip_ws();
                    if (consume('}')) break;
                    if (!consume(',')) {
                        error = "ожидалась ',' или '}' в JSON-объекте";
                        return false;
                    }
                    skip_ws();
                }

                skip_ws();
                if (pos_ != source_.size()) {
                    error = "лишние данные после JSON-объекта";
                    return false;
                }
                return true;
            }

        private:
            const std::string& source_;
            std::size_t pos_;

            void skip_ws() {
                while (pos_ < source_.size() &&
                    (source_[pos_] == ' ' || source_[pos_] == '\t' ||
                        source_[pos_] == '\r' || source_[pos_] == '\n')) {
                    ++pos_;
                }
            }

            bool consume(char expected) {
                if (pos_ < source_.size() && source_[pos_] == expected) {
                    ++pos_;
                    return true;
                }
                return false;
            }

            static int hex_value(char c) {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            }

            bool read_hex4(unsigned int& value) {
                if (pos_ + 4 > source_.size()) return false;
                value = 0;
                for (int i = 0; i < 4; ++i) {
                    int h = hex_value(source_[pos_++]);
                    if (h < 0) return false;
                    value = (value << 4) | static_cast<unsigned int>(h);
                }
                return true;
            }

            bool read_string(std::string& result) {
                if (!consume('"')) return false;
                result.clear();

                while (pos_ < source_.size()) {
                    unsigned char c =
                        static_cast<unsigned char>(source_[pos_++]);

                    if (c == '"') return true;
                    if (c < 0x20) return false;

                    if (c != '\\') {
                        result += static_cast<char>(c);
                        continue;
                    }

                    if (pos_ >= source_.size()) return false;
                    char escaped = source_[pos_++];

                    switch (escaped) {
                    case '"':  result += '"';  break;
                    case '\\': result += '\\'; break;
                    case '/':  result += '/';  break;
                    case 'b':  result += '\b'; break;
                    case 'f':  result += '\f'; break;
                    case 'n':  result += '\n'; break;
                    case 'r':  result += '\r'; break;
                    case 't':  result += '\t'; break;
                    case 'u': {
                        unsigned int cp = 0;
                        if (!read_hex4(cp)) return false;

                        // Обработка UTF-16 surrogate pair.
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            if (pos_ + 2 > source_.size() ||
                                source_[pos_] != '\\' ||
                                source_[pos_ + 1] != 'u') return false;
                            pos_ += 2;
                            unsigned int low = 0;
                            if (!read_hex4(low) ||
                                low < 0xDC00 || low > 0xDFFF) return false;
                            cp = 0x10000 + ((cp - 0xD800) << 10)
                                + (low - 0xDC00);
                        }
                        else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                            return false;
                        }

                        append_utf8(result, cp);
                        break;
                    }
                    default:
                        return false;
                    }
                }
                return false;
            }
        };

    } // namespace detail

    // Проверяет входные данные до вызова calculate().
    // Режимы:
    // "строгий"      — только каноническая запись XXX-XXX-XXX XX.
    // "только_сумма" — разделители могут отсутствовать или располагаться
    //                  произвольно; для расчёта используются 11 цифр.
    inline std::string validate(const Input& in) {
        if (!in.parse_error.empty()) {
            return in.parse_error;
        }

        if (in.nomer_snils.empty()) {
            return "поле 'номер_снилс' не может быть пустым";
        }

        if (in.rezhim_proverki != "строгий" &&
            in.rezhim_proverki != "только_сумма") {
            return "режим_проверки должен быть 'строгий' или 'только_сумма'";
        }

        for (char c : in.nomer_snils) {
            if (!detail::is_digit(c) && c != '-' && c != ' ') {
                return "номер_снилс должен содержать только цифры, дефисы и пробелы";
            }
        }

        const std::string clean = detail::digits_only(in.nomer_snils);
        if (clean.size() != 11) {
            return "номер_снилс должен содержать ровно 11 цифр";
        }

        if (in.rezhim_proverki == "строгий" &&
            !detail::has_strict_format(in.nomer_snils)) {
            return "в строгом режиме используйте формат XXX-XXX-XXX XX";
        }

        return "";
    }

    // Вычисляет контрольное число по первым девяти цифрам и сравнивает
    // его с последними двумя цифрами введённого номера.
    inline Output calculate(const Input& in) {
        Output out{};

        const std::string clean = detail::digits_only(in.nomer_snils);

        // Защита от прямого вызова calculate() без предварительной validate().
        if (clean.size() != 11) {
            out.kontrolnoe_chislo = "";
            out.rezultat_proverki = "ошибка: требуется 11 цифр";
            out.format_nomera = "некорректный";
            return out;
        }

        int sum = 0;
        for (int i = 0; i < 9; ++i) {
            const int digit = clean[static_cast<std::size_t>(i)] - '0';
            const int weight = 9 - i;
            sum += digit * weight;
        }

        int control_value = sum % 101;
        if (control_value == 100) {
            control_value = 0;
        }

        std::string calculated =
            (control_value < 10 ? "0" : "") + std::to_string(control_value);

        const std::string entered = clean.substr(9, 2);
        const bool checksum_matches = (calculated == entered);
        const bool strict_format = detail::has_strict_format(in.nomer_snils);

        out.kontrolnoe_chislo = calculated;
        out.rezultat_proverki = checksum_matches ? "верна" : "неверна";
        out.format_nomera = strict_format ? "корректный" : "неканонический";

        return out;
    }

    // Извлекает два строковых поля из JSON.
    // Поддерживаются русские и английские имена ключей.
    inline Input parse(const std::string& body) {
        Input in{};
        detail::JsonStringReader reader(body);

        if (!reader.read_object_fields(in.nomer_snils,
            in.rezhim_proverki,
            in.parse_error)) {
            return in;
        }

        return in;
    }

    // JObj::str() экранирует кавычки, обратные слеши и управляющие символы.
    inline std::string to_json(const Output& out) {
        JObj obj;
        obj.str("контрольное_число", out.kontrolnoe_chislo);
        obj.str("результат_проверки", out.rezultat_proverki);
        obj.str("формат_номера", out.format_nomera);
        obj.str("дата_и_время_запроса", out.data_vremya_zaprosa);
        return obj.str();
    }

} // namespace TaskVariant
