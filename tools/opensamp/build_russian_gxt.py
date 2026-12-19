#!/usr/bin/env python3
"""
Build GTA: San Andreas v4 binary RUSSIAN.GXT (CP1251) from AMERICAN.GXT,
translating all menus, options, HUD, map legend, controls, stats, days,
wasted/busted/mission banners, zones, radio stations, and common gameplay prompts.
"""

import os
import struct
import zlib

SRC_GXT = "/Users/lakomoor/ported/gtasa/GTA_SA_1.0/text/american.gxt"
DST_GXT = "/Users/lakomoor/ported/gtasa/GTA_SA_1.0/text/russian.gxt"


def gxt_hash(key: str) -> int:
    return (~zlib.crc32(key.upper().encode("ascii"))) & 0xFFFFFFFF


RU_MAIN = {
    # Language selector
    "FEL_ENG": "English",
    "FEL_FRE": "Французский",
    "FEL_GER": "Немецкий",
    "FEL_ITA": "Итальянский",
    "FEL_SPA": "Испанский",
    "FEL_RUS": "Русский",

    # Main / Pause menu
    "FEM_MM": "Главное меню",
    "FET_PAU": "Меню паузы",
    "FEP_STG": "Начать игру",
    "FEP_RES": "Продолжить",
    "FEP_OPT": "Настройки",
    "FEP_QUI": "Выйти из игры",
    "FEP_STA": "Статистика",
    "FEH_MAP": "Карта",
    "FEH_BRI": "Архив",
    "FEH_STA": "Статистика",
    "FEH_LOA": "Игра",
    "FEH_AUD": "Звук",
    "FEH_DIS": "Дисплей",
    "FEH_LAN": "Язык",
    "FEH_SGA": "НОВАЯ ИГРА",
    "FET_OPT": "Настройки",
    "FET_QG": "Выход из игры",
    "FET_SG": "Сохранить игру",
    "FET_LG": "Загрузить игру",
    "FET_CTL": "Управление",
    "FET_DEF": "По умолчанию",
    "FEO_CON": "Управление",
    "FEO_AUD": "Настройки звука",
    "FEO_DIS": "Настройки дисплея",
    "FEDS_TB": "Назад",

    # Game / Save / Load / Delete
    "FES_NGA": "Новая игра",
    "FES_LOA": "Загрузить игру",
    "FES_DEL": "Удалить игру",
    "FES_LMI": "Загрузить миссию",
    "FEN_NGS": "Выберите, какую новую игру вы хотите начать:",
    "FEN_NGX": "San Andreas (стандартная игра)",
    "FEN_MPX": "Пакет миссий",
    "FEM_SL1": "Слот сохранения 1 пуст",
    "FEM_SL2": "Слот сохранения 2 пуст",
    "FEM_SL3": "Слот сохранения 3 пуст",
    "FEM_SL4": "Слот сохранения 4 пуст",
    "FEM_SL5": "Слот сохранения 5 пуст",
    "FEM_SL6": "Слот сохранения 6 пуст",
    "FEM_SL7": "Слот сохранения 7 пуст",
    "FEM_SL8": "Слот сохранения 8 пуст",
    "FES_SEL": "Выберите сохранение для загрузки:",
    "FES_SED": "Выберите сохранение для удаления:",
    "FES_SES": "Выберите слот для сохранения:",
    "FES_SSC": "Сохранение выполнено. Нажмите OK для продолжения.",
    "FES_DSC": "Удаление выполнено. Нажмите OK для продолжения.",
    "FES_CMP": "Ошибка сохранения! Проверьте папку сохранений и попробуйте снова.",
    "FES_LCE": "Ошибка загрузки! Проверьте папку сохранений и попробуйте снова.",
    "FES_DEE": "Ошибка удаления! Проверьте папку сохранений и попробуйте снова.",
    "FES_NIM": "Ошибка сохранения! Текущий пакет миссий недоступен.",
    "FES_LCG": "Вы уверены, что хотите загрузить это сохранение?",
    "FESZ_CA": "Отмена",
    "FESZ_CS": "Повреждённое сохранение",
    "FESZ_QD": "Вы уверены, что хотите удалить это сохранение?",
    "FESZ_QL": "Весь несохранённый прогресс будет потерян. Загрузить?",
    "FESZ_QO": "Вы уверены, что хотите перезаписать это сохранение?",
    "FESZ_QC": "Перезаписать повреждённое сохранение?",
    "FESZ_QQ": "Вы уверены, что хотите начать новую игру?",
    "FESZ_QR": "Вы уверены, что хотите начать новую игру? Весь текущий прогресс будет потерян.",
    "FESZ_MR": "Начать новую стандартную игру? Текущий прогресс в пакете миссий будет потерян.",
    "FESZ_QM": "Загрузить пакет миссий San Andreas? Весь текущий прогресс будет потерян.",
    "FESZ_QZ": "Вы уверены, что хотите сохранить игру?",
    "FEQ_SRE": "Вы уверены, что хотите выйти? Весь несохранённый прогресс будет потерян.",
    "FEQ_SRW": "Вы уверены, что хотите выйти из игры?",
    "FES_CHE": "Внимание! Были активированы чит-коды. Это может повлиять на сохранение. Не рекомендуется сохраняться.",
    "FEC_LUN": "Ошибка загрузки. Файл повреждён, удалите его.",
    "FEC_SVU": "Не удалось сохранить.",
    "FEM_YES": "Да",
    "FEM_NO": "Нет",
    "FEM_OK": "OK",
    "FEC_OKK": "OK",
    "FEM_ON": "ВКЛ",
    "FEM_OFF": "ВЫКЛ",
    "FEM_PWT": "Пожалуйста, подождите...",

    # Display & Advanced settings
    "FED_BRI": "Яркость",
    "FED_HUD": "РЕЖИМ ИНТЕРФЕЙСА",
    "FED_RDR": "РЕЖИМ РАДАРА",
    "FED_RDM": "КАРТА И ЗНАЧКИ",
    "FED_RDB": "ТОЛЬКО ЗНАЧКИ",
    "FED_SUB": "Субтитры",
    "FED_GLS": "СОХРАНЯТЬ ФОТО ГАЛЕРЕИ",
    "FED_ADV": "ДОПОЛНИТЕЛЬНО",
    "FEM_LOD": "ДАЛЬНОСТЬ ПРОРИСОВКИ",
    "FEM_FRM": "ОГРАНИЧИТЕЛЬ КАДРОВ",
    "FED_WIS": "Широкоэкранный",
    "FED_FXQ": "КАЧЕСТВО ЭФФЕКТОВ",
    "FED_FXL": "НИЗКОЕ",
    "FED_FXM": "СРЕДНЕЕ",
    "FED_FXH": "ВЫСОКОЕ",
    "FED_FXV": "ОЧЕНЬ ВЫСОКОЕ",
    "FED_MIP": "МИП-МАППИНГ",
    "FED_AAS": "СГЛАЖИВАНИЕ",
    "FED_RES": "РАЗРЕШЕНИЕ",
    "FED_RDP": "Вы уверены, что хотите сбросить настройки по умолчанию?",

    # Audio settings
    "FEA_MUS": "Радио",
    "FEA_SFX": "Звуки",
    "FEA_BAS": "Эквалайзер радио",
    "FEA_ART": "АВТОНАСТРОЙКА РАДИО",
    "FEA_RSS": "Радиостанция",
    "FEA_TIT": "Своя музыка",
    "FEA_MPM": "РЕЖИМ ВОСПР.",
    "FEA_PR1": "РАДИО",
    "FEA_PR2": "СЛУЧАЙНО",
    "FEA_PR3": "ПО ПОРЯДКУ",
    "FEA_AMS": "АВТОСКАНИРОВАНИЕ",
    "FEA_SCN": "СКАНИРОВАТЬ ТРЕКИ",
    "FEA_SCS": "СВОИ ТРЕКИ УСПЕШНО НАЙДЕНЫ",
    "FEA_SCF": "НЕ УДАЛОСЬ НАЙТИ СВОИ ТРЕКИ",
    "FEA_SMP": "СКАНИРОВАНИЕ ТРЕКОВ - ПОДОЖДИТЕ~n~~n~Нажмите ESC для отмены",
    "FEA_SUB": "Чтобы слушать свою музыку в игре, добавьте треки или ярлыки в папку User Tracks.",

    # Controls
    "FEC_CFG": "КОНФИГУРАЦИЯ",
    "FET_SCN": "Мышь + Клав.",
    "FET_CCN": "Геймпад",
    "FEC_RED": "Назначить клавиши",
    "FET_CFT": "Пешком",
    "FET_CCR": "В транспорте",
    "FEC_MOU": "Настройки мыши",
    "FEC_MSH": "ЧУВСТВИТЕЛЬНОСТЬ МЫШИ",
    "FEC_IVV": "ИНВЕРСИЯ МЫШИ ПО ВЕРТ.",
    "FET_MST": "УПРАВЛЕНИЕ АВТО МЫШЬЮ",
    "FET_MFL": "ПОЛЁТ С МЫШЬЮ",
    "FEJ_TIT": "Настройки геймпада",
    "FEJ_INA": "ИНВЕРСИЯ ЛЕВОЙ ОСИ",
    "FEJ_INX": "ИНВЕРСИЯ ЛЕВОГО СТИКА X",
    "FEJ_INY": "ИНВЕРСИЯ ЛЕВОГО СТИКА Y",
    "FEJ_RNA": "ИНВЕРСИЯ ПРАВОЙ ОСИ",
    "FEJ_RNX": "ИНВЕРСИЯ ПРАВОГО СТИКА X",
    "FEJ_RNY": "ИНВЕРСИЯ ПРАВОГО СТИКА Y",
    "FEC_FIR": "Огонь",
    "FEC_FIA": "Доп. огонь",
    "FEC_NWE": "След. оружие/цель",
    "FEC_PWE": "Пред. оружие/цель",
    "FEC_FOR": "Вперёд",
    "FEC_BAC": "Назад",
    "FEC_LEF": "Влево",
    "FEC_RIG": "Вправо",
    "FEC_ZIN": "Приблизить",
    "FEC_ZOT": "Отдалить",
    "FEC_EEX": "Сесть/выйти",
    "FEC_CMR": "Сменить камеру",
    "FEC_JMP": "Прыжок",
    "FEC_SPN": "Бег",
    "FEC_TAR": "Прицел",
    "FEC_CRO": "Присесть",
    "FEC_PDW": "Шаг",
    "FEC_ANS": "Действие",
    "FEC_LBA": "Оглянуться",
    "FEC_LOL": "Смотреть влево",
    "FEC_LOR": "Смотреть вправо",
    "FEC_LUD": "Смотреть вверх",
    "FEC_LDU": "Смотреть вниз",
    "FEC_CEN": "Центр. камеру",
    "FEC_ACC": "Газ",
    "FEC_BRA": "Тормоз/Задний ход",
    "FEC_HND": "Ручной тормоз",
    "FEC_HRN": "Сигнал",
    "FEC_SUB": "Подмиссия",
    "FEC_RSC": "След. радиостанция",
    "FEC_RSP": "Пред. радиостанция",
    "FEC_RTS": "След. свой трек",
    "FEC_PLU": "Наклон вперёд/вниз",
    "FEC_PLD": "Наклон назад/вверх",
    "FEC_TFL": "Спец. упр. влево",
    "FEC_TFR": "Спец. упр. вправо",
    "FEC_TFU": "Спец. упр. вверх",
    "FEC_TFD": "Спец. упр. вниз",
    "FEC_COY": "Ответ - Да",
    "FEC_CON": "Ответ - Нет",
    "FEC_GPF": "Банда вперёд",
    "FEC_GPB": "Банда назад",
    "FEC_TSK": "Пропуск поездки",
    "FEC_VML": "Обзор мышью",
    "FEC_UNB": "НЕ НАЗНАЧЕНО",
    "FEC_CMP": "КОМБО: Смотреть влево + Смотреть вправо",
    "FEC_ERI": "Ошибка! Не все действия назначены на клавиши. Проверьте управление.~n~Нажмите ESC",
    "FEC_ER2": "Ошибка! Изменение управления пешком сбросило клавиши в транспорте.~n~Нажмите ESC",
    "FEC_ER3": "Ошибка! Изменение управления в транспорте сбросило клавиши пешком.~n~Нажмите ESC",

    # Helper hints
    "FEH_BPO": "ЛКМ / ENTER - НАЗАД",
    "FEH_JMP": "ЛКМ / ENTER - ОТКРЫТЬ МЕНЮ",
    "FEH_SNC": "ЛКМ / ENTER - СКАНИРОВАТЬ ТРЕКИ",
    "FEH_SSA": "СТРЕЛКИ - ВЫБОР~n~S - СОХРАНИТЬ В ФАЙЛ",
    "FEH_MPB": "СТРЕЛКИ - ВЫБОР~n~ENTER - ПЕРЕКЛЮЧИТЬ",
    "FEH_MPH": "ЛКМ/СТРЕЛКИ - ПРОКРУТКА~n~PGUP/PGDN/КОЛЕСО - МАСШТАБ~n~Z - ВСЯ КАРТА , L - ЛЕГЕНДА~n~ПКМ/T - МЕТКА , ПРОБЕЛ - ЗНАЧКИ~n~ESC - НАЗАД",
    "FET_APP": "ЛКМ / ENTER - ПРИМЕНИТЬ",
    "FET_MIG": "ВЛЕВО / ВПРАВО / КОЛЕСО - ИЗМЕНИТЬ",
    "FET_CIG": "BACKSPACE - ОЧИСТИТЬ~n~ЛКМ / ENTER - ИЗМЕНИТЬ",
    "FET_RIG": "НАЖМИТЕ НОВУЮ КЛАВИШУ~n~ESC - ОТМЕНА",
    "FET_EIG": "НЕЛЬЗЯ НАЗНАЧИТЬ КЛАВИШУ",
    "FET_HRD": "НАСТРОЙКИ ПО УМОЛЧАНИЮ ВОССТАНОВЛЕНЫ",
    "FET_RSO": "ИСХОДНАЯ НАСТРОЙКА ВОССТАНОВЛЕНА",
    "FET_STS": "СТАТИСТИКА СОХРАНЕНА В 'STATS.HTML'",

    # Stats & Map legend
    "FES_PLA": "ИГРОК",
    "FES_MON": "ДЕНЬГИ",
    "FES_WEA": "ОРУЖИЕ",
    "FES_CRI": "ПРЕСТУПЛЕНИЯ",
    "FES_GAN": "БАНДЫ",
    "FES_ACH": "ДОСТИЖЕНИЯ",
    "FES_MIS": "МИССИИ",
    "FES_MSC": "РАЗНОЕ",
    "FES_DAT": "ДАТА",
    "FES_CMI": "ПОСЛЕДНЯЯ МИССИЯ",
    "CRIMRA": "Криминальный рейтинг:",
    "CURWSKL": "Навык оружия",
    "STAT021": "Жир",
    "STAT022": "Выносливость",
    "STAT023": "Мускулы",
    "STAT025": "Привлекательность",
    "STAT068": "Авторитет",
    "STAT225": "Объём лёгких",
    "FE_MLG": "Легенда карты",
    "MAP_LEG": "Легенда",
    "FED_BL1": "Места",
    "FED_BL2": "Контакты",
    "FED_BL3": "Миссия",
    "FED_BL4": "Прочее",
    "FED_BL5": "Территории банд",
    "ITBEG": "В самом начале",

    # Map Legend icons
    "LG_01": "Игрок",
    "LG_02": "Аэродром",
    "LG_03": "Амму-Нация",
    "LG_04": "Парикмахерская",
    "LG_05": "Биг Смоук",
    "LG_06": "Лодочная станция",
    "LG_07": "Burger Shot",
    "LG_09": "Каталина",
    "LG_10": "Цезарь",
    "LG_11": "Cluckin' Bell",
    "LG_12": "Си-Джей",
    "LG_13": "C.R.A.S.H.",
    "LG_15": "Эммет",
    "LG_16": "Атака врагов",
    "LG_17": "Пожар",
    "LG_18": "Девушка",
    "LG_19": "Больница",
    "LG_20": "Синдикат Локо",
    "LG_21": "Мэдд Догг",
    "LG_22": "Мафия",
    "LG_23": "MC Strap",
    "LG_24": "Тюнинг-гараж",
    "LG_25": "Оу-Джи Лок",
    "LG_26": "Пиццерия",
    "LG_27": "Полиция",
    "LG_28": "Недвижимость в продаже",
    "LG_29": "Недвижимость",
    "LG_30": "Гонка",
    "LG_31": "Райдер",
    "LG_32": "Убежище",
    "LG_33": "Школа",
    "LG_34": "Покраска Pay 'n' Spray",
    "LG_35": "Свит",
    "LG_36": "Тату-салон",
    "LG_37": "Правда",
    "LG_39": "Ранчо Торено",
    "LG_40": "Триады",
    "LG_41": "Казино Триад",
    "LG_42": "Магазин одежды",
    "LG_43": "Вузи",
    "LG_44": "Зиро",
    "LG_45": "Дискотека",
    "LG_46": "Бар",
    "LG_47": "Ресторан",
    "LG_48": "Дальнобойщик",
    "LG_49": "Цель",
    "LG_50": "Объект",
    "LG_51": "Ограбление",
    "LG_52": "Гоночный турнир",
    "LG_53": "Спортзал",
    "LG_54": "Друг",
    "LG_55": "Угроза",
    "LG_56": "Точка интереса",
    "LG_57": "Штрафстоянка",
    "LG_58": "Varrios Los Aztecas",
    "LG_59": "Балласы",
    "LG_60": "Los Santos Vagos",
    "LG_61": "San Fierro Rifa",
    "LG_62": "Гроув-Стрит",
    "LG_63": "Тайна",
    "LG_64": "Метка игрока",
    "LG_65": "Ближайшая ВПП",
    "LG_66": "Карьер",
    "LG_67": "Закусочная",

    # Core gameplay banners & HUD
    "DEAD": "ПОТРАЧЕНО",
    "BUSTED": "АРЕСТОВАН",
    "M_PASS": "МИССИЯ ПРОЙДЕНА!",
    "M_PASSD": "МИССИЯ ПРОЙДЕНА!~n~~w~$~1~",
    "M_PASSR": "МИССИЯ ПРОЙДЕНА!~n~~w~АВТОРИТЕТ +",
    "M_FAIL": "МИССИЯ ПРОВАЛЕНА!",
    "CHEAT1": "Чит активирован",
    "CHEAT2": "Чит на оружие активирован",
    "CHEAT3": "Чит на здоровье активирован",
    "CHEAT4": "Чит на броню активирован",
    "CHEAT5": "Уровень розыска повышен",
    "CHEAT6": "Уровень розыска снят",
    "CHEAT7": "Погода изменена",
    "CHEAT8": "Чит отключён",
    "DAY_1": "ВС",
    "DAY_2": "ПН",
    "DAY_3": "ВТ",
    "DAY_4": "СР",
    "DAY_5": "ЧТ",
    "DAY_6": "ПТ",
    "DAY_7": "СБ",
    "GAN": "Гантон",
    "ELS": "Восточный Лос-Сантос",
    "LS": "Лос-Сантос",
    "SF": "Сан-Фиерро",
    "LV": "Лас-Вентурас",
    "IDLE": "Айдлвуд",
    "JEFF": "Джефферсон",
    "GLEN": "Глен-Парк",
    "MARK": "Маркет",
    "VINE": "Вайнвуд",
    "RODEO": "Родео",
    "SMB": "Пляж Санта-Мария",
    "VERO": "Пляж Верона",
    "MARI": "Марина",
    "DOCKS": "Оушен-Докс",
    "LSA": "Аэропорт Лос-Сантоса",
    "PERS": "Першинг-Сквер",
    "COMM": "Коммерция",
    "SKIP_1": "Если вы уже проходили эту дорогу в проваленной миссии, нажмите ~k~~CONVERSATION_YES~ для пропуска поездки.",
}


def parse_gxt(path: str):
    with open(path, "rb") as f:
        data = f.read()
    ver, bits = struct.unpack_from("<HH", data, 0)
    assert ver == 4 and bits == 8 and data[4:8] == b"TABL"
    tsize = struct.unpack_from("<I", data, 8)[0]
    ntab = tsize // 12
    tables = []
    for i in range(ntab):
        raw_name = data[12 + i * 12 : 12 + i * 12 + 8]
        name = raw_name.rstrip(b"\x00").decode("ascii")
        off = struct.unpack_from("<I", data, 12 + i * 12 + 8)[0]
        tkey_off = off if name == "MAIN" else off + 8
        assert data[tkey_off : tkey_off + 4] == b"TKEY"
        tkey_sz = struct.unpack_from("<I", data, tkey_off + 4)[0]
        tdat_hdr = tkey_off + 8 + tkey_sz
        assert data[tdat_hdr : tdat_hdr + 4] == b"TDAT"
        tdat_off = tdat_hdr + 8
        entries = {}
        for j in range(tkey_sz // 8):
            str_off, h = struct.unpack_from("<II", data, tkey_off + 8 + j * 8)
            end = data.index(b"\x00", tdat_off + str_off)
            entries[h] = data[tdat_off + str_off : end]
        tables.append((name, entries))
    return tables


def write_gxt(path: str, tables):
    # Compute table offsets after header (4) + TABL header (8) + ntab * 12
    ntab = len(tables)
    tabl_size = ntab * 12
    cur_off = 4 + 8 + tabl_size

    table_blobs = []
    tabl_entries = []

    for name, entries in tables:
        tabl_entries.append((name, cur_off))
        # Sort by hash (unsigned uint32 ascending, as GTA:SA uses binary search on TKEY!)
        sorted_hashes = sorted(entries.keys())
        tdat = bytearray()
        tkey = bytearray()
        for h in sorted_hashes:
            val = entries[h]
            tkey += struct.pack("<II", len(tdat), h)
            tdat += val + b"\x00"
        # Pad TDAT to 4 bytes
        while len(tdat) % 4 != 0:
            tdat += b"\x00"

        blob = bytearray()
        if name != "MAIN":
            blob += name.encode("ascii").ljust(8, b"\x00")[:8]
        blob += b"TKEY" + struct.pack("<I", len(tkey)) + tkey
        blob += b"TDAT" + struct.pack("<I", len(tdat)) + tdat
        table_blobs.append(bytes(blob))
        cur_off += len(blob)

    out = bytearray()
    out += struct.pack("<HH", 4, 8)
    out += b"TABL" + struct.pack("<I", tabl_size)
    for name, off in tabl_entries:
        out += name.encode("ascii").ljust(8, b"\x00")[:8] + struct.pack("<I", off)
    for blob in table_blobs:
        out += blob

    with open(path, "wb") as f:
        f.write(out)


def main():
    tables = parse_gxt(SRC_GXT)
    main_name, main_entries = tables[0]
    assert main_name == "MAIN"

    replaced = 0
    added = 0
    for k, ru_text in RU_MAIN.items():
        h = gxt_hash(k)
        encoded = ru_text.encode("cp1251", errors="replace")
        if h in main_entries:
            replaced += 1
        else:
            added += 1
        main_entries[h] = encoded

    write_gxt(DST_GXT, tables)
    print(f"Built {DST_GXT}: {len(tables)} tables, {replaced} MAIN entries translated, {added} added ({os.path.getsize(DST_GXT) / 1024:.1f} KB)")


if __name__ == "__main__":
    main()
