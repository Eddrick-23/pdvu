# /// script
# requires-python = ">=3.12"
# dependencies = [
#   'pyautogui'
# ]
# ///

import pyautogui

TOOL = "pdvu"  # default


def SET_TOOL(tool: str):
    global TOOL
    TOOL = tool


NEXT_PAGE_KEY = {
    "pdvu": lambda: pyautogui.press("right"),
    "tdf": lambda: pyautogui.press("right"),
}

PREV_PAGE_KEY = {
    "pdvu": lambda: pyautogui.press("left"),
    "tdf": lambda: pyautogui.press("left"),
}

GO_TO_PAGE_INPUT_KEY = {
    "pdvu": lambda: pyautogui.press("g"),
    "tdf": lambda: pyautogui.press("g"),
}

ENTER_SEARCH_KEY = {
    "pdvu": lambda: pyautogui.press("/"),
    "tdf": lambda: pyautogui.press("/"),
}

EXIT_SEARCH_KEY = {
    "pdvu": lambda: pyautogui.press("esc"),
    # Escape only dismisses tdf's message; an empty query clears the search.
    "tdf": lambda: pyautogui.press(["/", "enter"], interval=0.25),
}

# NOTE to allow zooming in tdf, we need to press g to put into the correct mode
ZOOM_IN_KEY = {
    "pdvu": lambda: pyautogui.press("="),
    "tdf": lambda: pyautogui.press("o"),
}
ZOOM_OUT_KEY = {
    "pdvu": lambda: pyautogui.press("-"),
    "tdf": lambda: pyautogui.press("O"),
}


def RESET_MODIFIERS():
    for key in ("shift", "command", "option", "ctrl", "fn"):
        pyautogui.keyUp(key)


def NEXT_PAGE():
    return NEXT_PAGE_KEY[TOOL]()


def PREV_PAGE():
    return PREV_PAGE_KEY[TOOL]()


def ENTER():
    return pyautogui.press("enter")


def ENTER_VALUE(val: str):
    pyautogui.write(val, interval=0.25)


def SCROLL_RIGHT(n: int):
    RESET_MODIFIERS()
    for i in range(n):
        NEXT_PAGE()
        pyautogui.sleep(0.5)


def FAST_SCROLL_RIGHT(n: int):
    RESET_MODIFIERS()
    for i in range(n):
        NEXT_PAGE()
        pyautogui.sleep(0.05)


def SCROLL_LEFT(n: int):
    RESET_MODIFIERS()
    for i in range(n):
        PREV_PAGE()
        pyautogui.sleep(0.5)


def FAST_SCROLL_LEFT(n: int):
    RESET_MODIFIERS()
    for i in range(n):
        PREV_PAGE()
        pyautogui.sleep(0.05)


def SET_WINDOW_AND_MODE(tool: str):
    if tool == "tdf":
        pyautogui.press("z")


def GO_TO_PAGE(n: int, sleep: float = 0.0):
    RESET_MODIFIERS()
    GO_TO_PAGE_INPUT_KEY[TOOL]()
    ENTER_VALUE(str(n))
    ENTER()
    pyautogui.sleep(sleep)


def ENTER_SEARCH(query: str):
    RESET_MODIFIERS()
    ENTER_SEARCH_KEY[TOOL]()
    ENTER_VALUE(query)


def SUBMIT_SEARCH(sleep: float = 0.0):
    ENTER()
    pyautogui.sleep(sleep)


def EXIT_SEARCH():
    RESET_MODIFIERS()
    EXIT_SEARCH_KEY[TOOL]()


def ZOOM_IN(n: int, sleep: float = 0.0):
    RESET_MODIFIERS()
    for i in range(n):
        ZOOM_IN_KEY[TOOL]()
        pyautogui.sleep(sleep)


def ZOOM_OUT(n: int, sleep: float = 0.0):
    RESET_MODIFIERS()
    for i in range(n):
        ZOOM_OUT_KEY[TOOL]()
        pyautogui.sleep(sleep)
