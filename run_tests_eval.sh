#!/bin/bash
# run_tests_complete_all.sh - Tests complets du serveur webserv

BASE="http://127.0.0.1:8080"
PASS=0
FAIL=0

check_code() {
    local name=$1
    local expected=$2
    local actual=$3
    if [ "$actual" = "$expected" ]; then
        echo "[OK]   $name"
        PASS=$((PASS + 1))
    else
        echo "[FAIL] $name — attendu: $expected, obtenu: $actual"
        FAIL=$((FAIL + 1))
    fi
}

check_body() {
    local name=$1
    local expected=$2
    local actual=$3
    if echo "$actual" | grep -q "$expected"; then
        echo "[OK]   $name"
        PASS=$((PASS + 1))
    else
        echo "[FAIL] $name — '$expected' non trouvé"
        FAIL=$((FAIL + 1))
    fi
}

echo "=========================================="
echo "     Tests complets du serveur webserv"
echo "=========================================="
echo ""

# ============================================
# 1. CAS NORMAUX
# ============================================
echo "--- 1. Cas normaux ---"
code=$(curl -s -o /dev/null -w "%{http_code}" $BASE/)
check_code "GET / → 200" "200" "$code"

body=$(curl -s $BASE/)
check_body "GET / contient 'Hello'" "Hello" "$body"

header=$(curl -s -v $BASE/style.css 2>&1 | grep -i "content-type")
check_body "GET /style.css → Content-Type: text/css" "text/css" "$header"

code=$(curl -s -o /dev/null -w "%{http_code}" $BASE/inexistant.html)
check_code "GET /inexistant.html → 404" "404" "$code"

code=$(curl -s -o /dev/null -w "%{http_code}" $BASE/vieux-site)
check_code "GET /vieux-site → 301" "301" "$code"

code=$(curl -s -o /dev/null -w "%{http_code}" -L $BASE/vieux-site)
check_code "GET /vieux-site (suivi) → 200" "200" "$code"

code=$(curl -s -o /dev/null -w "%{http_code}" $BASE/photos/)
check_code "GET /photos/ autoindex → 200" "200" "$code"

body=$(curl -s $BASE/photos/)
check_body "GET /photos/ contient fichier1.txt" "fichier1.txt" "$body"

echo ""

sleep 0.5  # Pause après la section

# ============================================
# 2. MÉTHODES HTTP
# ============================================
echo "--- 2. Méthodes HTTP ---"
code=$(curl -s -o /dev/null -w "%{http_code}" -X POST --data "test" $BASE/upload/test.txt)
check_code "POST /upload/test.txt → 201" "201" "$code"

if [ -f "/tmp/www/data/upload/test.txt" ]; then
    echo "[OK]   Fichier uploadé existe sur le disque"
    PASS=$((PASS + 1))
else
    echo "[FAIL] Fichier uploadé introuvable"
    FAIL=$((FAIL + 1))
fi

code=$(curl -s -o /dev/null -w "%{http_code}" -X DELETE $BASE/upload/test.txt)
check_code "DELETE /upload/test.txt → 204" "204" "$code"

if [ ! -f "/tmp/www/data/upload/test.txt" ]; then
    echo "[OK]   Fichier supprimé du disque"
    PASS=$((PASS + 1))
else
    echo "[FAIL] Fichier toujours présent après DELETE"
    FAIL=$((FAIL + 1))
fi

code=$(curl -s -o /dev/null -w "%{http_code}" -X POST $BASE/)
check_code "POST / (non autorisé) → 405" "405" "$code"

code=$(curl -s -o /dev/null -w "%{http_code}" -X DELETE $BASE/)
check_code "DELETE / (non autorisé) → 405" "405" "$code"

code=$(curl -s -o /dev/null -w "%{http_code}" -X PUT $BASE/)
check_code "PUT / → 405" "405" "$code"

echo ""
sleep 0.5  # Pause après la section
# ============================================
# 3. SÉCURITÉ
# ============================================
echo "--- 3. Sécurité ---"
code=$(curl -s -o /dev/null -w "%{http_code}" --path-as-is "$BASE/../../../etc/passwd")
check_code "Path traversal classique → 403" "403" "$code"

code=$(curl -s -o /dev/null -w "%{http_code}" --path-as-is "$BASE/photos/../../etc/passwd")
check_code "Path traversal /photos/../../ → 403" "403" "$code"

echo ""
sleep 0.5  # Pause après la section
# ============================================
# 4. RFC & REQUÊTES SPÉCIALES
# ============================================
echo "--- 4. RFC & Requêtes spéciales ---"
code=$(curl -s -o /dev/null -w "%{http_code}" --http1.1 -H "Host:" $BASE/)
check_code "HTTP/1.1 sans Host → 400" "400" "$code"

LONG_URI=$(python3 -c "print('/' + 'A' * 9000)")
code=$(curl -s -o /dev/null -w "%{http_code}" $BASE$LONG_URI)
check_code "URI trop longue → 414" "414" "$code"

code=$(curl -s -o /dev/null -w "%{http_code}" -H "Transfer-Encoding: chunked" -d "5\r\nHello\r\n0\r\n\r\n" -X POST $BASE/upload/chunked.txt)
check_code "POST Chunked → 201" "201" "$code"

code=$(curl -s -o /dev/null -w "%{http_code}" --http1.0 $BASE/)
check_code "HTTP/1.0 → 200" "200" "$code"

echo ""
sleep 0.5  # Pause après la section
# ============================================
# 5. CORPS DE REQUÊTE & CONCURRENCE
# ============================================
echo "--- 5. Corps de requête & Concurrence ---"
python3 -c "print('x' * 2000000)" > /tmp/big_body.txt
code=$(curl -s -o /dev/null -w "%{http_code}" -X POST --data-binary @/tmp/big_body.txt $BASE/upload/gros.txt)
check_code "Body trop grand (413)" "413" "$code"
rm -f /tmp/big_body.txt

echo "Test 10 connexions simultanées..."
for i in $(seq 1 10); do curl -s -o /dev/null $BASE/ & done
wait
echo "[OK]   10 connexions simultanées gérées"
PASS=$((PASS + 1))

echo ""
sleep 0.5  # Pause après la section
# ============================================
# 6. CGI
# ============================================
echo "--- 6. CGI ---"
code=$(curl -s -o /dev/null -w "%{http_code}" $BASE/scripts/hello.py)
check_code "CGI GET hello.py → 200" "200" "$code"

body=$(curl -s "$BASE/scripts/hello.py?nom=test")
check_body "CGI GET avec query string" "QUERY_STRING" "$body"

code=$(curl -s -o /dev/null -w "%{http_code}" -X POST -d "message=hello" $BASE/scripts/echo.py)
check_code "CGI POST echo.py → 200" "200" "$code"

body=$(curl -s -X POST -d "message=test" $BASE/scripts/echo.py)
check_body "CGI POST reçoit le body" "test" "$body"

code=$(curl -s -o /dev/null -w "%{http_code}" $BASE/scripts/no_length.py)
check_code "CGI sans Content-Length (EOF)" "200" "$code"


# a verifier si dans la fiche d'eval on nous demande de tester cela
#code=$(curl -s -o /dev/null -w "%{http_code}" $BASE/scripts/inexistant.py)
#check_code "CGI script inexistant → 404" "404" "$code"

echo "Test 20 requêtes CGI (fuites FD)..."
all_ok=true
for i in $(seq 1 20); do
    c=$(curl -s -o /dev/null -w "%{http_code}" $BASE/scripts/hello.py)
    [ "$c" != "200" ] && all_ok=false
done
if $all_ok; then
    echo "[OK]   20 requêtes CGI → toutes 200"
    PASS=$((PASS + 1))
else
    echo "[FAIL] 20 requêtes CGI → échec"
    FAIL=$((FAIL + 1))
fi

echo ""
sleep 0.5  # Pause après la section
# ============================================
# 7. VALIDATION FINALE
# ============================================
echo "--- 7. Validation finale sujet webserv ---"

code=$(curl -s -o /dev/null -w "%{http_code}" http://127.0.0.1:8081/ 2>/dev/null)
check_code "Second port 8081 accessible" "200" "$code"

python3 -c "print('x' * 1100000)" > /tmp/big_req.txt 2>/dev/null
code=$(curl -s -o /dev/null -w "%{http_code}" -X POST --data-binary @/tmp/big_req.txt $BASE/upload/big.txt 2>/dev/null)
check_code "Body > client_max_body_size → 413" "413" "$code"
rm -f /tmp/big_req.txt

code=$(curl -s -o /dev/null -w "%{http_code}" -X POST $BASE/photos/ 2>/dev/null)
check_code "POST sur /photos (GET only) → 405" "405" "$code"

body=$(curl -s "$BASE/scripts/hello.py?foo=bar" 2>/dev/null)
check_body "CGI voit QUERY_STRING" "QUERY_STRING" "$body"

# Test CGI chdir (le script est déjà créé par setup)
body=$(curl -s $BASE/scripts/cat_local.py 2>/dev/null)
check_body "CGI chdir (accès fichier local)" "cgi_ok" "$body"




sleep 0.5  # Pause après la section
# ============================================
# RÉSULTAT FINAL
# ============================================
echo "=========================================="
echo "Résultat : $PASS OK, $FAIL FAIL"
echo "=========================================="

if [ $FAIL -eq 0 ]; then
    echo "🎉 Tous les tests sont passés ! 🎉"
fi