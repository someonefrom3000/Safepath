/*
 * chatbot.c - SafePath Help Chatbot.
 *
 * ONLINE mode : when an API key is configured, every question is sent to the
 *               Anthropic Messages API using the "curl" program that comes
 *               with Windows 10/11 (no extra C library is needed).
 * OFFLINE mode: when there is no key, or the request fails, the original
 *               built-in keyword assistant answers instead.
 *
 * API key configuration (see README.md):
 *   1. environment variable ANTHROPIC_API_KEY, or
 *   2. file data/api_key.txt  (line 1 = key, optional line 2 = model name)
 * Optional environment variables: SAFEPATH_MODEL, SAFEPATH_API_URL.
 */
#include <ctype.h>
#include "shared.h"
#include "chatbot.h"

#define API_URL_DEFAULT "https://api.anthropic.com/v1/messages"
#define API_MODEL_DEFAULT "claude-sonnet-5-5"
#define API_VERSION "2023-06-01"
#define API_KEY_FILE DATA_DIR "/api_key.txt"
#define CHAT_REQUEST_FILE DATA_DIR "/_chat_request.json"
#define CHAT_RESPONSE_FILE DATA_DIR "/_chat_response.json"
#define CHAT_CONFIG_FILE DATA_DIR "/_chat_curl.cfg"

#define QUESTION_LEN 300
#define KEY_LEN 256
#define MODEL_LEN 80
#define URL_LEN 300
#define REQUEST_SIZE 40000
#define RESPONSE_SIZE 65536
#define ANSWER_LEN 4000
#define HISTORY_MESSAGES 6      /* last 3 question/answer pairs are sent for context */
#define HISTORY_TEXT 1500

/* Instructions that make the AI behave like the SafePath assistant. */
static const char systemPrompt[] =
    "You are SafePath Assistant, the built-in help chatbot of SafePath, a console "
    "public transport and safety system used in Bangladesh. Help passengers with bus "
    "routes, ticket booking, Pink Buses (women-focused buses with reserved female "
    "seats), safety reports, emergency reports, safety guidelines, driver ratings, "
    "monthly unlimited-ride bus subscriptions and the Where Am I map feature. "
    "Passenger menu options: 1 View all available routes, 2 Search direct routes, "
    "3 Find best route, 4 Book a ticket, 5 View my tickets, 6 Find Pink Buses, "
    "7 View driver profiles and ratings, 8 Rate a driver, 9 Submit a safety report, "
    "10 View safety guidelines, 11 Where Am I, 12 Monthly Bus Subscription, "
    "13 SafePath Help Chatbot, 14 Report an emergency, 15 View my reports and their status. "
    "Keep answers short (under 120 words), in plain text without markdown. "
    "If someone is in immediate danger, tell them to call the national emergency "
    "number 999 first and then send an emergency report in SafePath. "
    "If asked about something unrelated to SafePath, public transport or personal "
    "safety, politely say you can only help with SafePath topics. "
    "Never ask for or repeat passwords or API keys.";

/* Conversation memory so follow-up questions make sense. */
static char historyText[HISTORY_MESSAGES][HISTORY_TEXT];
static int historyCount = 0;

/* ====================== simple growing text buffer ====================== */

typedef struct
{
    char *data;
    size_t length;
    size_t capacity;
    int overflow;
} TextBuffer;

static void bufferAppendChar(TextBuffer *buffer, char c)
{
    if (buffer->length + 1 >= buffer->capacity)
    {
        buffer->overflow = 1;
        return;
    }
    buffer->data[buffer->length++] = c;
    buffer->data[buffer->length] = '\0';
}

static void bufferAppend(TextBuffer *buffer, const char *text)
{
    while (*text != '\0') bufferAppendChar(buffer, *text++);
}

/* Length of a valid UTF-8 character starting at s, or 0 if it is invalid. */
static int utf8SequenceLength(const unsigned char *s)
{
    if (s[0] < 0x80) return 1;
    if (s[0] >= 0xC2 && s[0] <= 0xDF && (s[1] & 0xC0) == 0x80) return 2;
    if (s[0] >= 0xE0 && s[0] <= 0xEF && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80)
    {
        if (s[0] == 0xE0 && s[1] < 0xA0) return 0;
        if (s[0] == 0xED && s[1] >= 0xA0) return 0;
        return 3;
    }
    if (s[0] >= 0xF0 && s[0] <= 0xF4 && (s[1] & 0xC0) == 0x80 &&
        (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80)
    {
        if (s[0] == 0xF0 && s[1] < 0x90) return 0;
        if (s[0] == 0xF4 && s[1] >= 0x90) return 0;
        return 4;
    }
    return 0;
}

/* Append text as the inside of a JSON string (adds escapes, drops invalid bytes). */
static void bufferAppendJson(TextBuffer *buffer, const char *text)
{
    const unsigned char *p = (const unsigned char *)text;
    char hex[8];
    int length, i;

    while (*p != '\0')
    {
        if (*p == '"') { bufferAppend(buffer, "\\\""); p++; }
        else if (*p == '\\') { bufferAppend(buffer, "\\\\"); p++; }
        else if (*p == '\n') { bufferAppend(buffer, "\\n"); p++; }
        else if (*p == '\r') { bufferAppend(buffer, "\\r"); p++; }
        else if (*p == '\t') { bufferAppend(buffer, "\\t"); p++; }
        else if (*p < 0x20)
        {
            sprintf(hex, "\\u%04x", (unsigned int)*p);
            bufferAppend(buffer, hex);
            p++;
        }
        else
        {
            length = utf8SequenceLength(p);
            if (length == 0)
            {
                bufferAppendChar(buffer, '?');
                p++;
            }
            else
            {
                for (i = 0; i < length; i++) bufferAppendChar(buffer, (char)p[i]);
                p += length;
            }
        }
    }
}

/* ====================== reading the API settings ====================== */

static void trimLine(char text[])
{
    size_t length = strlen(text);
    size_t start = 0;

    while (length > 0 && isspace((unsigned char)text[length - 1])) text[--length] = '\0';
    while (text[start] != '\0' && isspace((unsigned char)text[start])) start++;
    if (start > 0) memmove(text, text + start, strlen(text + start) + 1);
}

/* Only letters, digits, '-' and '_' are allowed, which also keeps the
   key from breaking the curl configuration file. */
static int keyLooksValid(const char key[])
{
    size_t i;

    if (key[0] == '\0') return 0;
    for (i = 0; key[i] != '\0'; i++)
    {
        if (!isalnum((unsigned char)key[i]) && key[i] != '-' && key[i] != '_') return 0;
    }
    return 1;
}

/* Returns 1 when a usable key was found. Sets *problem to a message otherwise. */
static int loadApiSettings(char key[], char model[], char url[], const char **problem)
{
    const char *envValue;
    FILE *file;
    char line[KEY_LEN];

    key[0] = '\0';
    copyText(model, API_MODEL_DEFAULT, MODEL_LEN);
    copyText(url, API_URL_DEFAULT, URL_LEN);
    *problem = NULL;

    file = fopen(API_KEY_FILE, "r");
    if (file != NULL)
    {
        if (fgets(line, sizeof(line), file) != NULL)
        {
            trimLine(line);
            copyText(key, line, KEY_LEN);
        }
        if (fgets(line, sizeof(line), file) != NULL)
        {
            trimLine(line);
            if (line[0] != '\0') copyText(model, line, MODEL_LEN);
        }
        fclose(file);
    }

    envValue = getenv("ANTHROPIC_API_KEY");
    if (envValue != NULL && envValue[0] != '\0')
    {
        copyText(key, envValue, KEY_LEN);
        trimLine(key);
    }
    envValue = getenv("SAFEPATH_MODEL");
    if (envValue != NULL && envValue[0] != '\0') copyText(model, envValue, MODEL_LEN);
    envValue = getenv("SAFEPATH_API_URL");
    if (envValue != NULL && envValue[0] != '\0') copyText(url, envValue, URL_LEN);

    if (key[0] == '\0') return 0;
    if (!keyLooksValid(key))
    {
        *problem = "the API key contains invalid characters (only letters, digits, - and _ are allowed)";
        key[0] = '\0';
        return 0;
    }
    if (strchr(model, '"') != NULL || strchr(model, '\\') != NULL ||
        strchr(url, '"') != NULL || strchr(url, '\\') != NULL)
    {
        *problem = "the model name or API address contains invalid characters";
        key[0] = '\0';
        return 0;
    }
    return 1;
}

/* ====================== reading the API answer ====================== */

static int hexValue(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Add one character code to the answer. Fancy punctuation becomes plain ASCII
   so that it looks right in the Windows console. */
static void appendCodePoint(char out[], int *pos, int size, unsigned long cp)
{
    const char *replacement = NULL;
    char encoded[5];
    int n = 0, i;

    if (cp == 0x2018 || cp == 0x2019) replacement = "'";
    else if (cp == 0x201C || cp == 0x201D) replacement = "\"";
    else if (cp == 0x2013 || cp == 0x2014) replacement = "-";
    else if (cp == 0x2026) replacement = "...";
    else if (cp == 0x2022) replacement = "-";
    else if (cp == 0x00A0) replacement = " ";

    if (replacement != NULL)
    {
        for (i = 0; replacement[i] != '\0' && *pos < size - 1; i++) out[(*pos)++] = replacement[i];
        return;
    }

    if (cp < 0x80) { encoded[n++] = (char)cp; }
    else if (cp < 0x800)
    {
        encoded[n++] = (char)(0xC0 | (cp >> 6));
        encoded[n++] = (char)(0x80 | (cp & 0x3F));
    }
    else if (cp < 0x10000)
    {
        encoded[n++] = (char)(0xE0 | (cp >> 12));
        encoded[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        encoded[n++] = (char)(0x80 | (cp & 0x3F));
    }
    else
    {
        encoded[n++] = (char)(0xF0 | (cp >> 18));
        encoded[n++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        encoded[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        encoded[n++] = (char)(0x80 | (cp & 0x3F));
    }
    if (*pos + n >= size) return;
    for (i = 0; i < n; i++) out[(*pos)++] = encoded[i];
}

/* Decode a JSON string starting just after its opening quote. */
static void decodeJsonString(const char *s, char out[], int size)
{
    int pos = 0;

    while (*s != '\0' && *s != '"' && pos < size - 1)
    {
        if (*s == '\\')
        {
            s++;
            if (*s == 'n') { out[pos++] = '\n'; s++; }
            else if (*s == 't') { out[pos++] = ' '; s++; }
            else if (*s == 'r' || *s == 'b' || *s == 'f') { s++; }
            else if (*s == 'u')
            {
                unsigned long cp = 0;
                int i, digit, ok = 1;

                for (i = 1; i <= 4; i++)
                {
                    digit = hexValue(s[i]);
                    if (digit < 0) { ok = 0; break; }
                    cp = cp * 16 + (unsigned long)digit;
                }
                if (!ok) { s++; continue; }
                s += 5;
                /* A high surrogate must be joined with the low surrogate that follows. */
                if (cp >= 0xD800 && cp <= 0xDBFF && s[0] == '\\' && s[1] == 'u')
                {
                    unsigned long low = 0;
                    for (i = 2; i <= 5; i++)
                    {
                        digit = hexValue(s[i]);
                        if (digit < 0) { low = 0; break; }
                        low = low * 16 + (unsigned long)digit;
                    }
                    if (low >= 0xDC00 && low <= 0xDFFF)
                    {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                        s += 6;
                    }
                }
                appendCodePoint(out, &pos, size, cp);
            }
            else if (*s != '\0') { out[pos++] = *s; s++; }   /* \" \\ \/ */
        }
        else if ((unsigned char)*s >= 0x80)
        {
            int length = utf8SequenceLength((const unsigned char *)s);
            unsigned long cp;

            if (length == 0) { s++; continue; }
            if (length == 2) cp = ((unsigned long)(s[0] & 0x1F) << 6) | (unsigned long)(s[1] & 0x3F);
            else if (length == 3)
                cp = ((unsigned long)(s[0] & 0x0F) << 12) | ((unsigned long)(s[1] & 0x3F) << 6) |
                     (unsigned long)(s[2] & 0x3F);
            else
                cp = ((unsigned long)(s[0] & 0x07) << 18) | ((unsigned long)(s[1] & 0x3F) << 12) |
                     ((unsigned long)(s[2] & 0x3F) << 6) | (unsigned long)(s[3] & 0x3F);
            appendCodePoint(out, &pos, size, cp);
            s += length;
        }
        else
        {
            out[pos++] = *s;
            s++;
        }
    }
    out[pos] = '\0';
}

/* Find  "key" : "value"  in the JSON text and decode the value. Returns 1 if found. */
static int findJsonString(const char *json, const char *key, char out[], int size)
{
    char pattern[40];
    const char *p = json;
    const char *q;
    size_t patternLength;

    sprintf(pattern, "\"%s\"", key);
    patternLength = strlen(pattern);

    while ((p = strstr(p, pattern)) != NULL)
    {
        q = p + patternLength;
        while (*q == ' ' || *q == '\n' || *q == '\t' || *q == '\r') q++;
        if (*q == ':')
        {
            q++;
            while (*q == ' ' || *q == '\n' || *q == '\t' || *q == '\r') q++;
            if (*q == '"')
            {
                decodeJsonString(q + 1, out, size);
                return 1;
            }
        }
        p += patternLength;
    }
    return 0;
}

/* ====================== calling the API ====================== */

static void addHistory(const char question[], const char answer[])
{
    if (historyCount + 2 > HISTORY_MESSAGES)
    {
        int i;
        for (i = 0; i + 2 < HISTORY_MESSAGES; i++)
            copyText(historyText[i], historyText[i + 2], HISTORY_TEXT);
        historyCount -= 2;
    }
    copyText(historyText[historyCount], question, HISTORY_TEXT);
    copyText(historyText[historyCount + 1], answer, HISTORY_TEXT);
    historyCount += 2;
}

/* Send the question to the API. Returns 1 and fills answer on success,
   otherwise returns 0 and fills reason with a short explanation. */
static int askApi(const char question[], const char key[], const char model[], const char url[],
                  char answer[], int answerSize, char reason[], int reasonSize)
{
    TextBuffer request;
    FILE *file;
    char *response;
    size_t responseLength;
    int i, status, success = 0;

    request.data = (char *)malloc(REQUEST_SIZE);
    response = (char *)malloc(RESPONSE_SIZE);
    if (request.data == NULL || response == NULL)
    {
        free(request.data);
        free(response);
        copyText(reason, "not enough memory", reasonSize);
        return 0;
    }
    request.data[0] = '\0';
    request.length = 0;
    request.capacity = REQUEST_SIZE;
    request.overflow = 0;

    /* ---- build the JSON request ---- */
    bufferAppend(&request, "{\"model\":\"");
    bufferAppendJson(&request, model);
    bufferAppend(&request, "\",\"max_tokens\":500,\"system\":\"");
    bufferAppendJson(&request, systemPrompt);
    bufferAppend(&request, "\",\"messages\":[");
    for (i = 0; i < historyCount; i++)
    {
        bufferAppend(&request, i % 2 == 0 ? "{\"role\":\"user\",\"content\":\"" :
                                            "{\"role\":\"assistant\",\"content\":\"");
        bufferAppendJson(&request, historyText[i]);
        bufferAppend(&request, "\"},");
    }
    bufferAppend(&request, "{\"role\":\"user\",\"content\":\"");
    bufferAppendJson(&request, question);
    bufferAppend(&request, "\"}]}");

    if (request.overflow)
    {
        copyText(reason, "the question is too long", reasonSize);
        free(request.data);
        free(response);
        return 0;
    }

    /* ---- write the request file and a temporary curl settings file ---- */
    file = fopen(CHAT_REQUEST_FILE, "wb");
    if (file == NULL)
    {
        copyText(reason, "could not create a temporary file in the data folder", reasonSize);
        free(request.data);
        free(response);
        return 0;
    }
    fwrite(request.data, 1, request.length, file);
    fclose(file);

    file = fopen(CHAT_CONFIG_FILE, "w");
    if (file == NULL)
    {
        remove(CHAT_REQUEST_FILE);
        copyText(reason, "could not create a temporary file in the data folder", reasonSize);
        free(request.data);
        free(response);
        return 0;
    }
    /* The key is placed in a settings file (not on the command line) and the
       file is deleted right after the call. */
    fprintf(file, "url = \"%s\"\n", url);
    fprintf(file, "silent\n");
    fprintf(file, "max-time = 60\n");
    fprintf(file, "header = \"x-api-key: %s\"\n", key);
    fprintf(file, "header = \"anthropic-version: %s\"\n", API_VERSION);
    fprintf(file, "header = \"content-type: application/json\"\n");
    fprintf(file, "data-binary = \"@%s\"\n", CHAT_REQUEST_FILE);
    fprintf(file, "output = \"%s\"\n", CHAT_RESPONSE_FILE);
    fclose(file);

    remove(CHAT_RESPONSE_FILE);
    status = system("curl -K \"" CHAT_CONFIG_FILE "\"");

    remove(CHAT_CONFIG_FILE);
    remove(CHAT_REQUEST_FILE);

    /* ---- read the response ---- */
    responseLength = 0;
    file = fopen(CHAT_RESPONSE_FILE, "rb");
    if (file != NULL)
    {
        responseLength = fread(response, 1, RESPONSE_SIZE - 1, file);
        fclose(file);
    }
    response[responseLength] = '\0';
    remove(CHAT_RESPONSE_FILE);

    if (status != 0 || responseLength == 0)
    {
        copyText(reason, "could not reach the AI service (check the internet connection and that curl is installed)", reasonSize);
    }
    else if (strstr(response, "\"type\":\"error\"") != NULL || strstr(response, "\"type\": \"error\"") != NULL)
    {
        char message[300];
        if (findJsonString(response, "message", message, sizeof(message)))
        {
            copyText(reason, "the AI service replied: ", reasonSize);
            strncat(reason, message, (size_t)reasonSize - strlen(reason) - 1);
        }
        else
        {
            copyText(reason, "the AI service returned an error", reasonSize);
        }
    }
    else if (findJsonString(response, "text", answer, answerSize) && answer[0] != '\0')
    {
        success = 1;
    }
    else
    {
        copyText(reason, "the AI service returned an unexpected reply", reasonSize);
    }

    free(request.data);
    free(response);
    return success;
}

/* ====================== built-in (offline) assistant ====================== */

/* True when "word" appears as a whole word, so "hi" does not match "this". */
static int containsWord(const char text[], const char word[])
{
    size_t length = strlen(word);
    const char *p = text;

    while ((p = strstr(p, word)) != NULL)
    {
        int startOk = (p == text) || !isalnum((unsigned char)p[-1]);
        int endOk = !isalnum((unsigned char)p[length]);
        if (startOk && endOk) return 1;
        p++;
    }
    return 0;
}

/* The original keyword assistant: answers common SafePath questions. */
static void offlineAnswer(const char question[])
{
    char lowerQuestion[QUESTION_LEN];
    int i;

    copyText(lowerQuestion, question, QUESTION_LEN);
    for (i = 0; lowerQuestion[i] != '\0'; i++)
        lowerQuestion[i] = (char)tolower((unsigned char)lowerQuestion[i]);

    if (containsWord(lowerQuestion, "hello") || containsWord(lowerQuestion, "hi") ||
        containsWord(lowerQuestion, "hey"))
    {
        printf("SafePath Assistant: Hello! How can I help you with SafePath today?\n");
    }
    else if (strstr(lowerQuestion, "route") || strstr(lowerQuestion, "destination") ||
             strstr(lowerQuestion, "where can") || strstr(lowerQuestion, "bus to"))
    {
        printf("SafePath Assistant: To find a bus route, choose 'View all available routes' "
               "or 'Search direct routes' from the passenger menu. You can also use "
               "'Find best route (Dijkstra)' to compare available route options.\n");
    }
    else if (strstr(lowerQuestion, "shortest") || strstr(lowerQuestion, "fastest") ||
             strstr(lowerQuestion, "cheapest") || strstr(lowerQuestion, "fare"))
    {
        printf("SafePath Assistant: SafePath helps you find suitable routes. Use "
               "'Find best route (Dijkstra)' to check the available best-route result. "
               "Route fares are shown with the route information when available.\n");
    }
    else if (strstr(lowerQuestion, "ticket") || strstr(lowerQuestion, "booking") ||
             strstr(lowerQuestion, "book"))
    {
        printf("SafePath Assistant: Choose 'Book a ticket' from the passenger menu "
               "and follow the instructions. To check your bookings later, choose "
               "'View my tickets'.\n");
    }
    else if (strstr(lowerQuestion, "pink bus") || strstr(lowerQuestion, "pinkbus") ||
             strstr(lowerQuestion, "female bus") || strstr(lowerQuestion, "women bus"))
    {
        printf("SafePath Assistant: SafePath includes a Pink Bus finder. Choose "
               "'Find Pink Buses' from the passenger menu to see the Pink Bus "
               "information available in the system.\n");
    }
    else if (strstr(lowerQuestion, "emergency") || strstr(lowerQuestion, "accident") ||
             strstr(lowerQuestion, "help me") || strstr(lowerQuestion, "danger"))
    {
        printf("SafePath Assistant: If you are in immediate danger or there is an "
               "accident, contact local emergency services (999) or the police immediately. "
               "Do not rely only on this chatbot. When it is safe, choose 'Report an "
               "emergency' from the passenger menu so the police can see it.\n");
    }
    else if (strstr(lowerQuestion, "safety report") || strstr(lowerQuestion, "report") ||
             strstr(lowerQuestion, "complain") || strstr(lowerQuestion, "complaint"))
    {
        printf("SafePath Assistant: You can submit a safety report from the passenger "
               "menu by choosing 'Submit a safety report'. Provide clear and accurate "
               "details so the responsible team can review the issue. Choose 'View my "
               "reports and their status' to follow it.\n");
    }
    else if (strstr(lowerQuestion, "guideline") || strstr(lowerQuestion, "rule") ||
             strstr(lowerQuestion, "safety tip") || strstr(lowerQuestion, "safe"))
    {
        printf("SafePath Assistant: Choose 'View safety guidelines' from the passenger "
               "menu to read the safety information stored in SafePath. Stay alert, "
               "keep your belongings secure, and report unsafe situations.\n");
    }
    else if (strstr(lowerQuestion, "driver") || strstr(lowerQuestion, "rating") ||
             strstr(lowerQuestion, "rate"))
    {
        printf("SafePath Assistant: Choose 'View driver profiles and ratings' to see "
               "driver information. To give feedback, choose 'Rate a driver' from "
               "the passenger menu.\n");
    }
    else if (strstr(lowerQuestion, "subscription") || strstr(lowerQuestion, "monthly") ||
             strstr(lowerQuestion, "unlimited"))
    {
        printf("SafePath Assistant: SafePath offers a monthly bus subscription for "
               "unlimited rides on a selected bus/route. Open 'Monthly Bus Subscription' "
               "to view plans, subscribe, check your subscription, or cancel it.\n");
    }
    else if (strstr(lowerQuestion, "location") || strstr(lowerQuestion, "where am i") ||
             strstr(lowerQuestion, "google map") || strstr(lowerQuestion, "maps"))
    {
        printf("SafePath Assistant: Choose 'Where Am I? (Open Google Maps)' from the "
               "passenger menu. It opens Google Maps in your web browser and requires "
               "an internet connection.\n");
    }
    else if (strstr(lowerQuestion, "account") || strstr(lowerQuestion, "password") ||
             strstr(lowerQuestion, "login") || strstr(lowerQuestion, "register"))
    {
        printf("SafePath Assistant: Use your passenger account to log in. If you are "
               "a new user, choose the passenger registration option from the main "
               "program menu. Keep your password private.\n");
    }
    else if (strstr(lowerQuestion, "thank"))
    {
        printf("SafePath Assistant: You're welcome! Safe travels with SafePath.\n");
    }
    else if (question[0] == '\0')
    {
        printf("SafePath Assistant: Please type a question, or type 0 to exit.\n");
    }
    else
    {
        printf("SafePath Assistant: I can answer common SafePath questions about "
               "routes, tickets, Pink Buses, safety reports, safety guidelines, "
               "driver ratings, subscriptions, and location. Please ask about one "
               "of these topics.\n");
    }
}

/* ====================== the chatbot screen ====================== */

void safePathChatbot(void)
{
    char question[QUESTION_LEN];
    char key[KEY_LEN];
    char model[MODEL_LEN];
    char url[URL_LEN];
    char answer[ANSWER_LEN];
    char reason[400];
    const char *problem = NULL;
    int online;

    historyCount = 0;
    online = loadApiSettings(key, model, url, &problem);

    printf("\n========================================\n");
    printf("          SAFEPATH HELP CHATBOT\n");
    printf("========================================\n");
    printf("Hello! I am SafePath Assistant.\n");
    printf("Ask me about routes, tickets, Pink Buses, safety, drivers,\n");
    printf("subscriptions, or other SafePath features.\n");
    if (online)
        printf("[AI mode: answers come from the AI service, model %s]\n", model);
    else if (problem != NULL)
        printf("[Built-in help mode: %s]\n", problem);
    else
        printf("[Built-in help mode: no API key found. See README.md to enable AI answers]\n");
    printf("Type 0 to return to the passenger menu.\n");

    while (!inputEnded)
    {
        printf("\nYou: ");
        fflush(stdout);
        readLine(question, sizeof(question));
        if (inputEnded) break;

        if (strcmp(question, "0") == 0)
        {
            printf("SafePath Assistant: Thank you for using SafePath. Travel safely!\n");
            break;
        }
        if (question[0] == '\0')
        {
            printf("SafePath Assistant: Please type a question, or type 0 to exit.\n");
            continue;
        }

        if (online)
        {
            answer[0] = '\0';
            reason[0] = '\0';
            printf("SafePath Assistant is thinking...\n");
            if (askApi(question, key, model, url, answer, sizeof(answer), reason, sizeof(reason)))
            {
                printf("SafePath Assistant: %s\n", answer);
                addHistory(question, answer);
            }
            else
            {
                printf("(AI unavailable: %s. Using built-in help instead.)\n", reason);
                offlineAnswer(question);
            }
        }
        else
        {
            offlineAnswer(question);
        }
    }

    secureClear(key, sizeof(key));
}
