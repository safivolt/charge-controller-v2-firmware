#!/usr/bin/env bash
# Upload a firmware image to ThingsBoard as an OTA package.
#
# Usage: upload_thingsboard.sh <image> <title> <version> <device profile>
#   The file is stored as <title>-v<version>.hex
#
# Environment: THINGSBOARD_URL, THINGSBOARD_USERNAME, THINGSBOARD_PASSWORD,
#              GITHUB_SHA
#
# Uploading does not assign the package to the profile or to any device.
set -euo pipefail

image=$1 title=$2 version=$3 profile=$4
file_name="${title}-v${version}.hex"

fail() {
  echo "::error::$*"
  exit 1
}

for name in THINGSBOARD_URL THINGSBOARD_USERNAME THINGSBOARD_PASSWORD GITHUB_SHA; do
  [ -n "${!name:-}" ] || fail "$name is not set"
done
[ -s "$image" ] || fail "$image is missing or empty"

# Keeps the token and the credentials off the command line
auth=$(mktemp)
trap 'rm -f "$auth"' EXIT

# api <path> [curl options]: prints the response body, fails on an HTTP error
api() {
  local path=$1 body
  shift
  if ! body=$(curl -sS --fail-with-body --connect-timeout 20 --max-time 300 \
      -H "@$auth" "$@" "$THINGSBOARD_URL$path"); then
    echo "::error::ThingsBoard request to $path failed: $body" >&2
    return 1
  fi
  printf '%s' "$body"
}

token=$(jq -n '{username: env.THINGSBOARD_USERNAME, password: env.THINGSBOARD_PASSWORD}' |
  api /api/auth/login -H 'Content-Type: application/json' --data-binary @- |
  jq -er .token) || fail "Could not log in to ThingsBoard"
echo "::add-mask::$token"
printf 'X-Authorization: Bearer %s\n' "$token" > "$auth"

# textSearch matches partial names, so the exact match is made here
profile_id=$(api /api/deviceProfileInfos -G -d pageSize=1000 -d page=0 \
    --data-urlencode "textSearch=$profile" |
  jq -r --arg name "$profile" '.data[] | select(.name == $name) | .id.id')
[ -n "$profile_id" ] || fail "Device profile $profile does not exist in ThingsBoard"

package=$(api /api/otaPackages -G -d pageSize=1000 -d page=0 \
    --data-urlencode "textSearch=$title" |
  jq -c --arg title "$title" --arg version "$version" \
    '.data[] | select(.title == $title and .version == $version)')

if [ -n "$package" ]; then
  package_id=$(jq -r .id.id <<< "$package")
  package=$(api "/api/otaPackage/info/$package_id")

  # Signatures are randomised, so a rebuild never has the same checksum. The
  # commit recorded in the description tells a re-run from a forgotten bump.
  if [ "$(jq -r '.additionalInfo.description // ""' <<< "$package")" != "Commit $GITHUB_SHA" ]; then
    fail "$title $version is already in ThingsBoard from another build. Raise FW_VERSION in CMakeLists.txt"
  fi
  if [ "$(jq -r .hasData <<< "$package")" = true ]; then
    echo "$file_name is already uploaded from this commit"
    exit 0
  fi
  # Otherwise an earlier run stopped before sending the file: finish it
else
  package_id=$(jq -n --arg profile "$profile_id" --arg title "$title" --arg version "$version" \
      '{
        deviceProfileId: {entityType: "DEVICE_PROFILE", id: $profile},
        type: "FIRMWARE",
        title: $title,
        version: $version,
        tag: "\($title) \($version)",
        additionalInfo: {description: "Commit \(env.GITHUB_SHA)"}
      }' |
    api /api/otaPackage -H 'Content-Type: application/json' --data-binary @- |
    jq -er .id.id)
fi

api "/api/otaPackage/$package_id?checksumAlgorithm=SHA256&checksum=$(sha256sum < "$image" | cut -d' ' -f1)" \
  -F "file=@$image;filename=$file_name;type=application/octet-stream" > /dev/null

echo "Uploaded $file_name for device profile $profile"
